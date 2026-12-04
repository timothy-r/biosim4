// simulation.cpp - Main thread

// main.cpp calls Simulation::run() with the command-line arguments.
// If there is no command line argument, the simulator will read the default
// config file ("biosim4.ini" in the current directory) to get the simulation
// parameters for this run. If there are one or more command line args, then
// argv[1] must contain the name of the config file which will be read instead
// of biosim4.ini. Any args after that are ignored. The simulator code is
// in namespace BS (for "biosim").

#include <iostream>
#include <chrono>
#include <cassert>
#include <cmath>
#include <cstdlib>
#include <utility>
#include <algorithm>
#include <omp.h>
#include "analysis.h"
#include "common/include/gridBuilder.h"
#include "domain/include/executeActions.h"
#include "domain/include/individualBuilder.h"
#include "domain/include/individualSensorContext.h"
#include "simulation.h"

namespace BS {

void Simulation::initializeWorld()
{
    generators.resize(params.numThreads);
    generators.front().initialize(params.deterministic, params.RNGSeed);

    grid.init(params.signalLayers, params.sizeX, params.sizeY);
    signals.init(params.signalLayers);
    people.init(params.population);
    imageWriter.startNewGeneration();
}


/**********************************************************************************************
Execute one simStep for one individual.

This executes in its own thread, invoked from the main simulator thread. First we execute
indiv.feedForward() which computes action values to be executed here. Some actions such as
signal emission(s) (pheromones), agent movement, or deaths will have been queued for
later execution at the end of the generation in single-threaded mode (the deferred queues
allow the main data structures (e.g., grid, signals) to be freely accessed read-only in all threads).

In order to be thread-safe, the main simulator-wide data structures and their
accessibility are:

    grid - read-only
    signals - (pheromones) read-write for the location where our agent lives
        using signals.increment(), read-only for other locations
    people - for other individuals, we can only read their index and genome.
        We have read-write access to our individual through the indiv argument.

The other important variables are:

    simStep - the current age of our agent, reset to 0 at the start of each generation.
         For many simulation scenarios, this matches our indiv.age member.
    generator - the random number generator for the current worker
**********************************************************************************************/
void Simulation::stepIndividual(Individual &indiv, unsigned simStep, RandomUintGenerator &generator)
{
    ++indiv.age; // for this implementation, tracks simStep
    const IndividualSensorContext sensorContext{
        grid, params.stepsPerGeneration, params.populationSensorRadius,
        static_cast<float>(params.signalSensorRadius), params.shortProbeBarrierDistance, SIGNAL_MAX,
        [this](unsigned layer, Coord loc) -> unsigned { return signals.getMagnitude(layer, loc); },
        [this](const std::shared_ptr<Genome> &genome, Coord loc) {
            if (grid.isInBounds(loc) && grid.isOccupiedAt(loc)) {
                const Individual &neighbor = people.getIndividual(loc);
                if (neighbor.alive) {
                    return genome->similarity(neighbor.genome, params.genomeComparisonMethod);
                }
            }
            return 0.0f;
        },
        [&generator]() -> unsigned { return generator(); },
        [](Sensor sensor, float value) {
            std::cout << "sensorVal=" << static_cast<int>(value) << " for " << sensorName(sensor) << std::endl;
        },
    };
    auto actionLevels = indiv.feedForward(simStep, sensorContext);
    executeActions(indiv, actionLevels, grid, people, signals, generator,
                   params.responsivenessCurveKFactor, params.killEnable);
}


/*
At the end of each sim step, this function is called in single-thread
mode to take care of several things:

1. We may kill off some agents if a "radioactive" scenario is in progress.
2. We may flag some agents as meeting some challenge criteria, if such
   a scenario is in progress.
3. We then drain the deferred death queue.
4. We then drain the deferred movement queue.
5. We fade the signal layer(s) (pheromones).
6. We save the resulting world condition as a single image frame (if
   params.saveVideo is true).
*/

void Simulation::endOfStep(unsigned simStep, unsigned generation, RandomUintGenerator &generator)
{
    if (params.challenge == CHALLENGE_RADIOACTIVE_WALLS) {
        // During the first half of the generation, the west wall is radioactive,
        // where X == 0. In the last half of the generation, the east wall is
        // radioactive, where X = the area width - 1. There's an exponential
        // falloff of the danger, falling off to zero at the arena half line.
        int16_t radioactiveX = (simStep < params.stepsPerGeneration / 2) ? 0 : params.sizeX - 1;

        for (uint16_t index = 1; index <= params.population; ++index) { // index 0 is reserved
            Individual &indiv = people[index];
            if (indiv.alive) {
                int16_t distanceFromRadioactiveWall = std::abs(indiv.loc.x - radioactiveX);
                if (distanceFromRadioactiveWall < params.sizeX / 2) {
                    float chanceOfDeath = 1.0 / distanceFromRadioactiveWall;
                    if (generator() / (float)RANDOM_UINT_MAX < chanceOfDeath) {
                        people.queueForDeath(indiv);
                    }
                }
            }
        }
    }

    // If the individual is touching any wall, we set its challengeFlag to true.
    // At the end of the generation, all those with the flag true will reproduce.
    if (params.challenge == CHALLENGE_TOUCH_ANY_WALL) {
        for (uint16_t index = 1; index <= params.population; ++index) { // index 0 is reserved
            Individual &indiv = people[index];
            if (indiv.loc.x == 0 || indiv.loc.x == params.sizeX - 1
             || indiv.loc.y == 0 || indiv.loc.y == params.sizeY - 1) {
                indiv.challengeBits = true;
            }
        }
    }

    // If this challenge is enabled, the individual gets a bit set in their challengeBits
    // member if they are within a specified radius of a barrier center. They have to
    // visit the barriers in sequential order.
    if (params.challenge == CHALLENGE_LOCATION_SEQUENCE) {
        float radius = 9.0;
        for (uint16_t index = 1; index <= params.population; ++index) { // index 0 is reserved
            Individual &indiv = people[index];
            for (unsigned n = 0; n < grid.getBarrierCenters().size(); ++n) {
                unsigned bit = 1 << n;
                if ((indiv.challengeBits & bit) == 0) {
                    if ((indiv.loc - grid.getBarrierCenters()[n]).length() <= radius) {
                        indiv.challengeBits |= bit;
                    }
                    break;
                }
            }
        }
    }

    people.drainDeathQueue();
    people.drainMoveQueue();
    signals.fade(0); // takes layerNum  todo!!!

    // saveVideoFrameSync() is the synchronous version of saveVideFrame()
    if (params.saveVideo &&
                ((generation % params.videoStride) == 0
                 || generation <= params.videoSaveFirstFrames
                 || (generation >= params.parameterChangeGenerationNumber
                     && generation <= params.parameterChangeGenerationNumber + params.videoSaveFirstFrames))) {
        if (!imageWriter.saveVideoFrameSync(simStep, generation)) {
            std::cout << "imageWriter busy" << std::endl;
        }
    }
}


void Simulation::endOfGeneration(unsigned generation)
{
    if (params.saveVideo &&
                ((generation % params.videoStride) == 0
                 || generation <= params.videoSaveFirstFrames
                 || (generation >= params.parameterChangeGenerationNumber
                     && generation <= params.parameterChangeGenerationNumber + params.videoSaveFirstFrames))) {
        imageWriter.saveGenerationVideo(generation);
    }

    if (params.updateGraphLog && (generation == 1 || ((generation % params.updateGraphLogStride) == 0))) {
        [[maybe_unused]] const int status = std::system(params.graphLogUpdateCommand.c_str());
    }
}


// Requires that the grid, signals, and people containers have been allocated.
// This will erase the grid and signal layers, then create a new population in
// the people container at random locations with random genomes.
void Simulation::initializeRandomPopulation(RandomUintGenerator &generator)
{
    // The grid has already been allocated, just clear and reuse it
    grid.zeroFill();

    // use a GridBuilder to create the barriers
    auto barrierType = GridBuilder::barrierType(params.barrierType);

    GridBuilder gridBuilder = GridBuilder(generator);
    gridBuilder.createBarrier(grid, barrierType);

    // grid.createBarrier(params.barrierType);

    // The signal layers have already been allocated, so just reuse them
    signals.zeroFill();

    GenomeBuilder genomeBuilder = GenomeBuilder(
        generator, params.genomeInitialLengthMin, params.genomeInitialLengthMax, params.genomeMaxLength,
        params.pointMutationRate, params.geneInsertionDeletionRate, params.deletionRatio,
        params.sexualReproduction, params.chooseParentsByFitness
    );

    IndividualBuilder individualBuilder = IndividualBuilder(
        generator, grid, genomeBuilder, params.longProbeDistance, params.maxNumberNeurons
    );

    // Spawn the population. The people container has already been allocated,
    // just clear and reuse it
    for (uint16_t index = 1; index <= params.population; ++index) {

        individualBuilder.initIndividual(people[index], index);

        // people[index].initialize(
        //     index,
        //     findEmptyLocation(grid),
        //     genomeBuilder.makeRandomGenome(),
        //     DirFactory::random8(generator));
    }
}

// Coord findEmptyLocation(Grid grid) {
//     Coord loc;
//     uint16_t size_x = grid.sizeX();
//     uint16_t size_y = grid.sizeY();

//     while (true) {
//         loc.x = generator(0, size_x - 1);
//         loc.y = generator(0, size_y - 1);
//         if (grid.isEmptyAt(loc)) {
//             break;
//         }
//     }
//     return loc;
// }

// Requires a container with one or more parent genomes to choose from.
// Called from spawnNewGeneration(). This requires that the grid, signals, and
// people containers have been allocated. This will erase the grid and signal
// layers, then create a new population in the people container with random
// locations and genomes derived from the container of parent genomes.
void Simulation::initializeNewGeneration(const std::vector<std::shared_ptr<Genome>> &parentGenomes,
                                         RandomUintGenerator &generator)
{
    // extern Genome generateChildGenome(const std::vector<Genome> &parentGenomes);

    // The grid, signals, and people containers have already been allocated, just
    // clear them if needed and reuse the elements
    grid.zeroFill();

    auto barrierType = GridBuilder::barrierType(params.barrierType);

    GridBuilder gridBuilder = GridBuilder(generator);
    gridBuilder.createBarrier(grid, barrierType);

    // grid.createBarrier(params.barrierType);
    signals.zeroFill();

    GenomeBuilder genomeBuilder = GenomeBuilder(
        generator, params.genomeInitialLengthMin, params.genomeInitialLengthMax, params.genomeMaxLength,
        params.pointMutationRate, params.geneInsertionDeletionRate, params.deletionRatio,
        params.sexualReproduction, params.chooseParentsByFitness
    );

    IndividualBuilder individualBuilder = IndividualBuilder(
        generator, grid, genomeBuilder, params.longProbeDistance, params.maxNumberNeurons
    );

    // Spawn the population. This overwrites all the elements of people[]
    for (uint16_t index = 1; index <= params.population; ++index) {

        individualBuilder.reinitIndividual(people[index], index, parentGenomes);

        // people[index].initialize(
        //     index,
        //     findEmptyLocation(grid),
        //     genomeBuilder.generateChildGenome(parentGenomes),
        //     DirFactory::random8(generator)
        // );
    }
}


// Returns true and a score 0.0..1.0 if passed, false if failed
std::pair<bool, float> Simulation::passedSurvivalCriterion(const Individual &indiv, unsigned challenge) const
{
    if (!indiv.alive) {
        return { false, 0.0 };
    }

    switch(challenge) {

    // Survivors are those inside the circular area defined by
    // safeCenter and radius
    case CHALLENGE_CIRCLE:
        {
            Coord safeCenter { (int16_t)(params.sizeX / 4.0), (int16_t)(params.sizeY / 4.0) };
            float radius = params.sizeX / 4.0;

            Coord offset = safeCenter - indiv.loc;
            float distance = offset.length();
            return distance <= radius ?
                  std::pair<bool, float> { true, (radius - distance) / radius }
                : std::pair<bool, float> { false, 0.0 };
        }

    // Survivors are all those on the right side of the arena
    case CHALLENGE_RIGHT_HALF:
        return indiv.loc.x > params.sizeX / 2 ?
              std::pair<bool, float> { true, 1.0 }
            : std::pair<bool, float> { false, 0.0 };

    // Survivors are all those on the right quarter of the arena
    case CHALLENGE_RIGHT_QUARTER:
        return indiv.loc.x > params.sizeX / 2 + params.sizeX / 4 ?
              std::pair<bool, float> { true, 1.0 }
            : std::pair<bool, float> { false, 0.0 };

    // Survivors are all those on the left eighth of the arena
    case CHALLENGE_LEFT_EIGHTH:
        return indiv.loc.x < params.sizeX / 8 ?
              std::pair<bool, float> { true, 1.0 }
            : std::pair<bool, float> { false, 0.0 };

    // Survivors are those not touching the border and with exactly the number
    // of neighbors defined by neighbors and radius, where neighbors includes self
    case CHALLENGE_STRING:
        {
            unsigned minNeighbors = 22;
            unsigned maxNeighbors = 2;
            float radius = 1.5;

            if (grid.isBorder(indiv.loc)) {
                return { false, 0.0 };
            }

            unsigned count = 0;
            auto f = [&](Coord loc2){
                if (grid.isOccupiedAt(loc2)) ++count;
            };

            grid.visitNeighborhood(indiv.loc, radius, f);
            if (count >= minNeighbors && count <= maxNeighbors) {
                return { true, 1.0 };
            } else {
                return { false, 0.0 };
            }
        }

    // Survivors are those within the specified radius of the center. The score
    // is linearly weighted by distance from the center.
    case CHALLENGE_CENTER_WEIGHTED:
        {
            Coord safeCenter { (int16_t)(params.sizeX / 2.0), (int16_t)(params.sizeY / 2.0) };
            float radius = params.sizeX / 3.0;

            Coord offset = safeCenter - indiv.loc;
            float distance = offset.length();
            return distance <= radius ?
                  std::pair<bool, float> { true, (radius - distance) / radius }
                : std::pair<bool, float> { false, 0.0 };
        }

    // Survivors are those within the specified radius of the center
    case CHALLENGE_CENTER_UNWEIGHTED:
        {
            Coord safeCenter { (int16_t)(params.sizeX / 2.0), (int16_t)(params.sizeY / 2.0) };
            float radius = params.sizeX / 3.0;

            Coord offset = safeCenter - indiv.loc;
            float distance = offset.length();
            return distance <= radius ?
                  std::pair<bool, float> { true, 1.0 }
                : std::pair<bool, float> { false, 0.0 };
        }

    // Survivors are those within the specified outer radius of the center and with
    // the specified number of neighbors in the specified inner radius.
    // The score is not weighted by distance from the center.
    case CHALLENGE_CENTER_SPARSE:
        {
            Coord safeCenter { (int16_t)(params.sizeX / 2.0), (int16_t)(params.sizeY / 2.0) };
            float outerRadius = params.sizeX / 4.0;
            float innerRadius = 1.5;
            unsigned minNeighbors = 5;  // includes self
            unsigned maxNeighbors = 8;

            Coord offset = safeCenter - indiv.loc;
            float distance = offset.length();
            if (distance <= outerRadius) {
                unsigned count = 0;
                auto f = [&](Coord loc2){
                    if (grid.isOccupiedAt(loc2)) ++count;
                };

                grid.visitNeighborhood(indiv.loc, innerRadius, f);
                if (count >= minNeighbors && count <= maxNeighbors) {
                    return { true, 1.0 };
                }
            }
            return { false, 0.0 };
        }

    // Survivors are those within the specified radius of any corner.
    // Assumes square arena.
    case CHALLENGE_CORNER:
        {
            assert(params.sizeX == params.sizeY);
            float radius = params.sizeX / 8.0;

            float distance = (Coord(0, 0) - indiv.loc).length();
            if (distance <= radius) {
                return { true, 1.0 };
            }
            distance = (Coord(0, params.sizeY - 1) - indiv.loc).length();
            if (distance <= radius) {
                return { true, 1.0 };
            }
            distance = (Coord(params.sizeX - 1, 0) - indiv.loc).length();
            if (distance <= radius) {
                return { true, 1.0 };
            }
            distance = (Coord(params.sizeX - 1, params.sizeY - 1) - indiv.loc).length();
            if (distance <= radius) {
                return { true, 1.0 };
            }
            return { false, 0.0 };
        }

    // Survivors are those within the specified radius of any corner. The score
    // is linearly weighted by distance from the corner point.
    case CHALLENGE_CORNER_WEIGHTED:
        {
            assert(params.sizeX == params.sizeY);
            float radius = params.sizeX / 4.0;

            float distance = (Coord(0, 0) - indiv.loc).length();
            if (distance <= radius) {
                return { true, (radius - distance) / radius };
            }
            distance = (Coord(0, params.sizeY - 1) - indiv.loc).length();
            if (distance <= radius) {
                return { true, (radius - distance) / radius };
            }
            distance = (Coord(params.sizeX - 1, 0) - indiv.loc).length();
            if (distance <= radius) {
                return { true, (radius - distance) / radius };
            }
            distance = (Coord(params.sizeX - 1, params.sizeY - 1) - indiv.loc).length();
            if (distance <= radius) {
                return { true, (radius - distance) / radius };
            }
            return { false, 0.0 };
        }

    // This challenge is handled in Simulation::endOfStep(), where individuals may die
    // at the end of any sim step. There is nothing else to do here at the
    // end of a generation. All remaining alive become parents.
    case CHALLENGE_RADIOACTIVE_WALLS:
        return { true, 1.0 };

    // Survivors are those touching any wall at the end of the generation
    case CHALLENGE_AGAINST_ANY_WALL:
        {
            bool onEdge = indiv.loc.x == 0 || indiv.loc.x == params.sizeX - 1
                       || indiv.loc.y == 0 || indiv.loc.y == params.sizeY - 1;

            if (onEdge) {
                return { true, 1.0 };
            } else {
                return { false, 0.0 };
            }
        }

    // This challenge is partially handled in Simulation::endOfStep(), where individuals
    // that are touching a wall are flagged in their Individual record. They are
    // allowed to continue living. Here at the end of the generation, any that
    // never touch a wall will die. All that touched a wall at any time during
    // their life will become parents.
    case CHALLENGE_TOUCH_ANY_WALL:
        if (indiv.challengeBits != 0) {
            return { true, 1.0 };
        } else {
            return { false, 0.0 };
        }

    // Everybody survives and are candidate parents, but scored by how far
    // they migrated from their birth location.
    case CHALLENGE_MIGRATE_DISTANCE:
        {
            //unsigned requiredDistance = params.sizeX / 2.0;
            float distance = indiv.distanceMoved() / (float)(std::max(params.sizeX, params.sizeY));
            return { true, distance };
        }

    // Survivors are all those on the left or right eighths of the arena
    case CHALLENGE_EAST_WEST_EIGHTHS:
        return indiv.loc.x < params.sizeX / 8 || indiv.loc.x >= (params.sizeX - params.sizeX / 8)?
              std::pair<bool, float> { true, 1.0 }
            : std::pair<bool, float> { false, 0.0 };

    // Survivors are those within radius of any barrier center. Weighted by distance.
    case CHALLENGE_NEAR_BARRIER:
        {
            float radius;
            //radius = 20.0;
            radius = params.sizeX / 2;
            //radius = params.sizeX / 4;

            const std::vector<Coord> barrierCenters = grid.getBarrierCenters();
            float minDistance = 1e8;
            for (auto& center : barrierCenters) {
                float distance = (indiv.loc - center).length();
                if (distance < minDistance) {
                    minDistance = distance;
                }
            }
            if (minDistance <= radius) {
                return { true, 1.0 - (minDistance / radius) };
            } else {
                return { false, 0.0 };
            }
        }

    // Survivors are those not touching a border and with exactly one neighbor which has no other neighbor
    case CHALLENGE_PAIRS:
        {
            bool onEdge = indiv.loc.x == 0 || indiv.loc.x == params.sizeX - 1
                       || indiv.loc.y == 0 || indiv.loc.y == params.sizeY - 1;

            if (onEdge) {
                return { false, 0.0 };
            }

            unsigned count = 0;
            for (int16_t x = indiv.loc.x - 1; x <= indiv.loc.x + 1; ++x) {
                for (int16_t y = indiv.loc.y - 1; y <= indiv.loc.y + 1; ++y) {
                    Coord tloc = { x, y };
                    if (tloc != indiv.loc && grid.isInBounds(tloc) && grid.isOccupiedAt(tloc)) {
                        ++count;
                        if (count == 1) {
                            for (int16_t x1 = tloc.x - 1; x1 <= tloc.x + 1; ++x1) {
                                for (int16_t y1 = tloc.y - 1; y1 <= tloc.y + 1; ++y1) {
                                    Coord tloc1 = { x1, y1 };
                                    if (tloc1 != tloc && tloc1 != indiv.loc && grid.isInBounds(tloc1) && grid.isOccupiedAt(tloc1)) {
                                        return { false, 0.0 };
                                    }
                                }
                            }
                        } else {
                            return { false, 0.0 };
                        }
                    }
                }
            }
            if (count == 1) {
                return { true, 1.0 };
            } else {
                return { false, 0.0 };
            }
        }

    // Survivors are those that contacted one or more specified locations in a sequence,
    // ranked by the number of locations contacted. There will be a bit set in their
    // challengeBits member for each location contacted.
    case CHALLENGE_LOCATION_SEQUENCE:
        {
            unsigned count = 0;
            unsigned bits = indiv.challengeBits;
            unsigned maxNumberOfBits = sizeof(bits) * 8;

            for (unsigned n = 0; n < maxNumberOfBits; ++n) {
                if ((bits & (1 << n)) != 0) {
                    ++count;
                }
            }
            if (count > 0) {
                return { true, count / (float)maxNumberOfBits };
            } else {
                return { false, 0.0 };
            }
        }
        break;

    // Survivors are all those within the specified radius of the NE corner
    case CHALLENGE_ALTRUISM_SACRIFICE:
        {
            //float radius = params.sizeX / 3.0; // in 128^2 world, holds 1429 agents
            float radius = params.sizeX / 4.0; // in 128^2 world, holds 804 agents
            //float radius = params.sizeX / 5.0; // in 128^2 world, holds 514 agents

            float distance = (Coord(params.sizeX - params.sizeX / 4, params.sizeY - params.sizeY / 4) - indiv.loc).length();
            if (distance <= radius) {
                return { true, (radius - distance) / radius };
            } else {
                return { false, 0.0 };
            }
        }

    // Survivors are those inside the circular area defined by
    // safeCenter and radius
    case CHALLENGE_ALTRUISM:
        {
            Coord safeCenter { (int16_t)(params.sizeX / 4.0), (int16_t)(params.sizeY / 4.0) };
            float radius = params.sizeX / 4.0; // in a 128^2 world, holds 3216

            Coord offset = safeCenter - indiv.loc;
            float distance = offset.length();
            return distance <= radius ?
                  std::pair<bool, float> { true, (radius - distance) / radius }
                : std::pair<bool, float> { false, 0.0 };
        }

    default:
        assert(false);
    }
}


// At this point, the deferred death queue and move queue have been processed
// and we are left with zero or more individuals who will repopulate the
// world grid.
// In order to redistribute the new population randomly, we will save all the
// surviving genomes in a container, then clear the grid of indexes and generate
// new individuals. This is inefficient when there are lots of survivors because
// we could have reused (with mutations) the survivors' genomes and neural
// nets instead of rebuilding them.
// Returns number of survivor-reproducers.
// Must be called in single-thread mode between generations.
unsigned Simulation::spawnNewGeneration(unsigned generation, unsigned murderCount, RandomUintGenerator &generator)
{
    unsigned sacrificedCount = 0; // for the altruism challenge

    // This container will hold the indexes and survival scores (0.0..1.0)
    // of all the survivors who will provide genomes for repopulation.
    std::vector<std::pair<uint16_t, float>> parents; // <indiv index, score>

    // This container will hold the genomes of the survivors
    std::vector<std::shared_ptr<Genome>> parentGenomes;

    if (params.challenge != CHALLENGE_ALTRUISM) {
        // First, make a list of all the individuals who will become parents; save
        // their scores for later sorting. Indexes start at 1.
        for (uint16_t index = 1; index <= params.population; ++index) {
            std::pair<bool, float> passed = passedSurvivalCriterion(people[index], params.challenge);
            // Save the parent genome if it results in valid neural connections
            // ToDo: if the parents no longer need their genome record, we could
            // possibly do a move here instead of copy, although it's doubtful that
            // the optimization would be noticeable.
            if (passed.first && !people[index].nnet.connections.empty()) {
                parents.push_back( { index, passed.second } );
            }
        }
    } else {
        // For the altruism challenge, test if the agent is inside either the sacrificial
        // or the spawning area. We'll count the number in the sacrificial area and
        // save the genomes of the ones in the spawning area, saving their scores
        // for later sorting. Indexes start at 1.

        bool considerKinship = true;
        std::vector<uint16_t> sacrificesIndexes; // those who gave their lives for the greater good

        for (uint16_t index = 1; index <= params.population; ++index) {
            // This the test for the spawning area:
            std::pair<bool, float> passed = passedSurvivalCriterion(people[index], CHALLENGE_ALTRUISM);
            if (passed.first && !people[index].nnet.connections.empty()) {
                parents.push_back( { index, passed.second } );
            } else {
                // This is the test for the sacrificial area:
                passed = passedSurvivalCriterion(people[index], CHALLENGE_ALTRUISM_SACRIFICE);
                if (passed.first && !people[index].nnet.connections.empty()) {
                    if (considerKinship) {
                        sacrificesIndexes.push_back(index);
                    } else {
                        ++sacrificedCount;
                    }
                }
            }
        }

        unsigned generationToApplyKinship = 10;
        constexpr unsigned altruismFactor = 10; // the saved:sacrificed ratio

        if (considerKinship) {
            if (generation > generationToApplyKinship) {
                // Todo: optimize!!!
                float threshold = 0.7;

                std::vector<std::pair<uint16_t, float>> survivingKin;
                for (unsigned passes = 0; passes < altruismFactor; ++passes) {
                    for (uint16_t sacrificedIndex : sacrificesIndexes) {
                        // randomize the next loop so we don't keep using the first one repeatedly
                        unsigned startIndex = generator(0, parents.size() - 1);
                        for (unsigned count = 0; count < parents.size(); ++count) {
                            const std::pair<uint16_t, float> &possibleParent = parents[(startIndex + count) % parents.size()];
                            const std::shared_ptr<Genome> g1 = people[sacrificedIndex].genome;
                            const std::shared_ptr<Genome> g2 = people[possibleParent.first].genome;
                            float similarity = g1->similarity(g2, params.genomeComparisonMethod);
                            if (similarity >= threshold) {
                                survivingKin.push_back(possibleParent);
                                // mark this one so we don't use it again?
                                break;
                            }
                        }
                    }
                }
                std::cout << parents.size() << " passed, "
                                            << sacrificesIndexes.size() << " sacrificed, "
                                            << survivingKin.size() << " saved" << std::endl; // !!!
                parents = std::move(survivingKin);
            }
        } else {
            // Limit the parent list
            unsigned numberSaved = sacrificedCount * altruismFactor;
            std::cout << parents.size() << " passed, " << sacrificedCount << " sacrificed, " << numberSaved << " saved" << std::endl; // !!!
            if (!parents.empty() && numberSaved < parents.size()) {
                parents.erase(parents.begin() + numberSaved, parents.end());
            }
        }
    }

    // Sort the indexes of the parents by their fitness scores
    std::sort(parents.begin(), parents.end(),
        [](const std::pair<uint16_t, float> &parent1, const std::pair<uint16_t, float> &parent2) {
            return parent1.second > parent2.second;
        });

    // Assemble a list of all the parent genomes. These will be ordered by their
    // scores if the parents[] container was sorted by score
    parentGenomes.reserve(parents.size());
    for (const std::pair<uint16_t, float> &parent : parents) {
        parentGenomes.push_back(people[parent.first].genome);
    }

    std::cout << "Gen " << generation << ", " << parentGenomes.size() << " survivors" << std::endl;
    appendEpochLog(generation, parentGenomes.size(), murderCount, people, params, generator);

    // Now we have a container of zero or more parents' genomes

    if (!parentGenomes.empty()) {
        // Spawn a new generation
        initializeNewGeneration(parentGenomes, generator);
    } else {
        // Special case: there are no surviving parents: start the simulation over
        // from scratch with randomly-generated genomes
        initializeRandomPopulation(generator);
    }

    return parentGenomes.size();
}


/********************************************************************************
Start of simulator

All the agents are randomly placed with random genomes at the start. The outer
loop is generation, the inner loop is simStep. There is a fixed number of
simSteps in each generation. Agents can die at any simStep and their corpses
remain until the end of the generation. At the end of the generation, the
dead corpses are removed, the survivors reproduce and then die. The newborns
are placed at random locations, signals (pheromones) are updated, simStep is
reset to 0, and a new generation proceeds.

The paramManager manages all the simulator parameters. It starts with defaults,
then keeps them updated as the config file (biosim4.ini) changes.

The main simulator-wide data structures are:
    grid - where the agents live (identified by their non-zero index). 0 means empty.
    signals - multiple layers overlay the grid, hold pheromones
    people - an indexed set of agents of type Individual; indexes start at 1

The important simulator-wide variables are:
    generation - starts at 0, then increments every time the agents die and reproduce.
    simStep - reset to 0 at the start of each generation; fixed number per generation.
    generators - an independent random number generator for each worker

The threads are:
    main thread - simulator
    stepIndividual() - called by the workers in the simulation loop
    imageWriter - saves image frames used to make a movie (possibly not threaded
        due to unresolved bugs when threaded)
********************************************************************************/
void Simulation::run(int argc, char **argv)
{
    printSensorsActions(); // show the agents' capabilities

    paramManager.setDefaults();
    paramManager.registerConfigFile(argc > 1 ? argv[1] : "biosim4.ini");
    paramManager.updateFromConfigFile(0);
    paramManager.checkParameters(); // check and report any problems

    initializeWorld();

    // If imageWriter is to be run in its own thread, start it here:
    //std::thread t(&ImageWriter::saveFrameThread, &imageWriter);

    // Unit tests:
    //unitTestConnectNeuralNetWiringFromGenome();
    //unitTestGridVisitNeighborhood(grid);

    unsigned generation = 0;
    initializeRandomPopulation(generators.front());
    runMode = RunMode::RUN;
    unsigned murderCount;

    // Inside the parallel region, be sure that shared data is not modified. Do the
    // modifications in the single-thread regions.
    #pragma omp parallel num_threads(params.numThreads) default(shared)
    {
        const unsigned thread = omp_get_thread_num();
        auto &generator = generators[thread];
        generator.initialize(params.deterministic, params.RNGSeed, thread);

        while (runMode == RunMode::RUN && generation < params.maxGenerations) { // generation loop
            #pragma omp single
            murderCount = 0; // for reporting purposes

            for (unsigned simStep = 0; simStep < params.stepsPerGeneration; ++simStep) {

                // multithreaded loop: index 0 is reserved, start at 1
                #pragma omp for schedule(auto)
                for (unsigned indivIndex = 1; indivIndex <= params.population; ++indivIndex) {
                    if (people[indivIndex].alive) {
                        stepIndividual(people[indivIndex], simStep, generator);
                    }
                }

                // In single-thread mode: this executes deferred, queued deaths and movements,
                // updates signal layers (pheromone), etc.
                #pragma omp single
                {
                    murderCount += people.deathQueueSize();
                    endOfStep(simStep, generation, generator);
                }
            }

            #pragma omp single
            {
                endOfGeneration(generation);
                paramManager.updateFromConfigFile(generation + 1);
                unsigned numberSurvivors = spawnNewGeneration(generation, murderCount, generator);
                if (numberSurvivors > 0 && (generation % params.genomeAnalysisStride == 0)) {
                    displaySampleGenomes(people, params.population, params.displaySampleGenomes);
                }
                if (numberSurvivors == 0) {
                    generation = 0;  // start over
                } else {
                    ++generation;
                }
            }
        }
    }
    displaySampleGenomes(people, params.population, 3); // final report, for debugging

    std::cout << "Simulator exit." << std::endl;

    // If imageWriter is in its own thread, stop it and wait for it here:
    //imageWriter.abort();
    //t.join();
}

} // end namespace BS
