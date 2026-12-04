// simulator.cpp - Main thread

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
#include "domain/include/executeActions.h"
#include "domain/include/individualSensorContext.h"
#include "simulation.h"
#include "simulator.h"     // the simulator data structures

namespace BS {

extern void displaySampleGenomes(unsigned count);

RandomUintGenerator randomUint;

Grid grid;        // The 2D world where the creatures live
Signals signals{grid};  // A 2D array of pheromones that overlay the world grid
People people{grid};      // The container of all the individuals in the population

// The paramManager maintains a private copy of the parameter values, and a copy
// is available read-only through global variable p. Although this is not
// foolproof, you should be able to modify the config file during a simulation
// run and modify many of the parameters. See params.cpp and params.h for more info.
ParamManager paramManager;
const Params &p { paramManager.getParamRef() }; // read-only params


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
    randomUint - global random number generator, a private instance is given to each thread
**********************************************************************************************/
void Simulation::stepIndividual(Individual &indiv, unsigned simStep)
{
    ++indiv.age; // for this implementation, tracks simStep
    const IndividualSensorContext sensorContext{
        grid, p.stepsPerGeneration, p.populationSensorRadius,
        p.signalSensorRadius, p.shortProbeBarrierDistance, SIGNAL_MAX,
        [](unsigned layer, Coord loc) -> unsigned { return signals.getMagnitude(layer, loc); },
        [](const std::shared_ptr<Genome> &genome, Coord loc) {
            if (grid.isInBounds(loc) && grid.isOccupiedAt(loc)) {
                const Individual &neighbor = people.getIndividual(loc);
                if (neighbor.alive) {
                    return genome->similarity(neighbor.genome, p.genomeComparisonMethod);
                }
            }
            return 0.0f;
        },
        []() -> unsigned { return randomUint(); },
        [](Sensor sensor, float value) {
            std::cout << "sensorVal=" << static_cast<int>(value) << " for " << sensorName(sensor) << std::endl;
        },
    };
    auto actionLevels = indiv.feedForward(simStep, sensorContext);
    executeActions(indiv, actionLevels, grid, people, signals, randomUint,
                   p.responsivenessCurveKFactor, p.killEnable);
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
   p.saveVideo is true).
*/

void Simulation::endOfStep(unsigned simStep, unsigned generation)
{
    if (p.challenge == CHALLENGE_RADIOACTIVE_WALLS) {
        // During the first half of the generation, the west wall is radioactive,
        // where X == 0. In the last half of the generation, the east wall is
        // radioactive, where X = the area width - 1. There's an exponential
        // falloff of the danger, falling off to zero at the arena half line.
        int16_t radioactiveX = (simStep < p.stepsPerGeneration / 2) ? 0 : p.sizeX - 1;

        for (uint16_t index = 1; index <= p.population; ++index) { // index 0 is reserved
            Individual &indiv = people[index];
            if (indiv.alive) {
                int16_t distanceFromRadioactiveWall = std::abs(indiv.loc.x - radioactiveX);
                if (distanceFromRadioactiveWall < p.sizeX / 2) {
                    float chanceOfDeath = 1.0 / distanceFromRadioactiveWall;
                    if (randomUint() / (float)RANDOM_UINT_MAX < chanceOfDeath) {
                        people.queueForDeath(indiv);
                    }
                }
            }
        }
    }

    // If the individual is touching any wall, we set its challengeFlag to true.
    // At the end of the generation, all those with the flag true will reproduce.
    if (p.challenge == CHALLENGE_TOUCH_ANY_WALL) {
        for (uint16_t index = 1; index <= p.population; ++index) { // index 0 is reserved
            Individual &indiv = people[index];
            if (indiv.loc.x == 0 || indiv.loc.x == p.sizeX - 1
             || indiv.loc.y == 0 || indiv.loc.y == p.sizeY - 1) {
                indiv.challengeBits = true;
            }
        }
    }

    // If this challenge is enabled, the individual gets a bit set in their challengeBits
    // member if they are within a specified radius of a barrier center. They have to
    // visit the barriers in sequential order.
    if (p.challenge == CHALLENGE_LOCATION_SEQUENCE) {
        float radius = 9.0;
        for (uint16_t index = 1; index <= p.population; ++index) { // index 0 is reserved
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
    if (p.saveVideo &&
                ((generation % p.videoStride) == 0
                 || generation <= p.videoSaveFirstFrames
                 || (generation >= p.parameterChangeGenerationNumber
                     && generation <= p.parameterChangeGenerationNumber + p.videoSaveFirstFrames))) {
        if (!imageWriter.saveVideoFrameSync(simStep, generation)) {
            std::cout << "imageWriter busy" << std::endl;
        }
    }
}


void Simulation::endOfGeneration(unsigned generation)
{
    if (p.saveVideo &&
                ((generation % p.videoStride) == 0
                 || generation <= p.videoSaveFirstFrames
                 || (generation >= p.parameterChangeGenerationNumber
                     && generation <= p.parameterChangeGenerationNumber + p.videoSaveFirstFrames))) {
        imageWriter.saveGenerationVideo(generation);
    }

    if (p.updateGraphLog && (generation == 1 || ((generation % p.updateGraphLogStride) == 0))) {
        [[maybe_unused]] const int status = std::system(p.graphLogUpdateCommand.c_str());
    }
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
    randomUint - global random number generator

The threads are:
    main thread - simulator
    stepIndividual() - called by the workers in the simulation loop
    imageWriter - saves image frames used to make a movie (possibly not threaded
        due to unresolved bugs when threaded)
********************************************************************************/
void Simulation::run(int argc, char **argv)
{
    printSensorsActions(); // show the agents' capabilities

    // Simulator parameters are available read-only through the global
    // variable p after paramManager is initialized.
    // Todo: remove the hardcoded parameter filename.
    paramManager.setDefaults();
    paramManager.registerConfigFile(argc > 1 ? argv[1] : "biosim4.ini");
    paramManager.updateFromConfigFile(0);
    paramManager.checkParameters(); // check and report any problems

    randomUint.initialize(p.deterministic, p.RNGSeed); // seed the RNG for main-thread use

    // Allocate container space. Once allocated, these container elements
    // will be reused in each new generation.
    grid.init(p.signalLayers, p.sizeX, p.sizeY); // the land on which the people live
    signals.init(p.signalLayers);  // where the pheromones waft
    people.init(p.population); // the people themselves

    // If imageWriter is to be run in its own thread, start it here:
    //std::thread t(&ImageWriter::saveFrameThread, &imageWriter);

    // Unit tests:
    //unitTestConnectNeuralNetWiringFromGenome();
    //unitTestGridVisitNeighborhood();

    unsigned generation = 0;
    initializeRandomPopulation();
    runMode = RunMode::RUN;
    unsigned murderCount;

    // Inside the parallel region, be sure that shared data is not modified. Do the
    // modifications in the single-thread regions.
    #pragma omp parallel num_threads(p.numThreads) default(shared)
    {
        randomUint.initialize(p.deterministic, p.RNGSeed, omp_get_thread_num());

        while (runMode == RunMode::RUN && generation < p.maxGenerations) { // generation loop
            #pragma omp single
            murderCount = 0; // for reporting purposes

            for (unsigned simStep = 0; simStep < p.stepsPerGeneration; ++simStep) {

                // multithreaded loop: index 0 is reserved, start at 1
                #pragma omp for schedule(auto)
                for (unsigned indivIndex = 1; indivIndex <= p.population; ++indivIndex) {
                    if (people[indivIndex].alive) {
                        stepIndividual(people[indivIndex], simStep);
                    }
                }

                // In single-thread mode: this executes deferred, queued deaths and movements,
                // updates signal layers (pheromone), etc.
                #pragma omp single
                {
                    murderCount += people.deathQueueSize();
                    endOfStep(simStep, generation);
                }
            }

            #pragma omp single
            {
                endOfGeneration(generation);
                paramManager.updateFromConfigFile(generation + 1);
                unsigned numberSurvivors = spawnNewGeneration(generation, murderCount);
                if (numberSurvivors > 0 && (generation % p.genomeAnalysisStride == 0)) {
                    displaySampleGenomes(p.displaySampleGenomes);
                }
                if (numberSurvivors == 0) {
                    generation = 0;  // start over
                } else {
                    ++generation;
                }
            }
        }
    }
    displaySampleGenomes(3); // final report, for debugging

    std::cout << "Simulator exit." << std::endl;

    // If imageWriter is in its own thread, stop it and wait for it here:
    //imageWriter.abort();
    //t.join();
}

} // end namespace BS
