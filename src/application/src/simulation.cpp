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
#include <cmath>
#include <cstdlib>
#include <exception>
#include <stdexcept>
#include <string>
#include <omp.h>
#include "../../domain/include/challenge.h"
#include "../../domain/include/executeActions.h"
#include "../../domain/include/individualSensorContext.h"
#include "../../domain/include/parentSelector.h"
#include "../include/simulation.h"
#include "../include/simulationOutput.h"
#include "../include/worldBuilder.h"

namespace BS {

Simulation::Simulation(SimulationOutput &output) : output{output}
{
}

void Simulation::initializeWorld()
{
    generators.resize(params.numThreads);
    generators.front().initialize(params.deterministic, params.RNGSeed);

    grid.init(params.sizeX, params.sizeY);
    signals.init(params.signalLayers);
    people.init(params.population);
    output.startWorld(grid, people);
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
            if (const Individual *neighbor = people.findIndividual(loc)) {
                return genome->similarity(neighbor->genome, params.genomeComparisonMethod);
            }
            return 0.0f;
        },
        [&generator]() -> unsigned { return generator(); },
        [this](Sensor sensor, float value) { output.reportInvalidSensorReading(sensor, value); },
    };
    auto actionLevels = indiv.feedForward(simStep, sensorContext);
    executeActions(indiv, actionLevels, people, signals, generator,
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
    Challenge::fromId(params.challenge).value().recordStep(
        people, grid, simStep, params.stepsPerGeneration, generator);

    people.drainDeathQueue();
    people.drainMoveQueue();
    signals.fade(0); // takes layerNum  todo!!!

    if (shouldSaveVideo(generation)) {
        output.saveVideoFrame(simStep, generation, params.displayScale, params.agentSize);
    }
}


bool Simulation::shouldSaveVideo(unsigned generation) const
{
    if (!params.saveVideo) {
        return false;
    }

    const auto window = params.videoSaveFirstFrames;
    const auto changedAt = lastScheduledChangeGeneration;
    return generation % params.videoStride == 0
        || (window > 0
            && (generation <= window
                || (changedAt && generation >= *changedAt && generation - *changedAt <= window)));
}

void Simulation::endOfGeneration(unsigned generation)
{
    if (shouldSaveVideo(generation)) {
        output.saveGenerationVideo(generation, params.imageDir);
    }

    if (params.updateGraphLog && (generation == 1 || ((generation % params.updateGraphLogStride) == 0))) {
        output.updateGraphLog(params.graphLogUpdateCommand);
    }
}


void Simulation::buildPopulation(RandomUintGenerator &generator,
                                 const std::vector<std::shared_ptr<Genome>> &parentGenomes)
{
    const WorldBuilder::Settings settings{
        params.barrierType,
        params.genomeInitialLengthMin,
        params.genomeInitialLengthMax,
        params.genomeMaxLength,
        params.pointMutationRate,
        params.geneInsertionDeletionRate,
        params.deletionRatio,
        params.sexualReproduction,
        params.chooseParentsByFitness,
        params.longProbeDistance,
        params.maxNumberNeurons,
    };
    WorldBuilder{grid, signals, people}.buildPopulation(settings, generator, parentGenomes);
}


// Select parents after the step queues have been drained, report the epoch, and rebuild the world.
unsigned Simulation::spawnNewGeneration(unsigned generation, unsigned murderCount, RandomUintGenerator &generator)
{
    const auto challenge = Challenge::fromId(params.challenge).value();
    const auto selection = ParentSelector{grid, people}.select(
        challenge, generation, params.genomeComparisonMethod, generator);
    if (const auto &counts = selection.altruism) {
        std::cout << counts->eligible << " passed, " << counts->sacrificed << " sacrificed, "
                  << counts->saved << " saved" << std::endl;
    }

    const auto &parentGenomes = selection.genomes;
    std::cout << "Gen " << generation << ", " << parentGenomes.size() << " survivors" << std::endl;
    // Preserve the simulation's random stream when the log cannot be opened.
    auto samplingGenerator = generator;
    const EpochLogEntry epoch{
        generation,
        static_cast<unsigned>(parentGenomes.size()),
        murderCount,
        people.geneticDiversity(params.genomeComparisonMethod, samplingGenerator),
        people.averageGenomeLength(samplingGenerator),
    };
    if (output.appendEpochLog(epoch, params.logDir)) {
        generator = samplingGenerator;
    }

    // With no surviving parents, the builder creates a random population.
    buildPopulation(generator, parentGenomes);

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
    output - records results and captures video frames
********************************************************************************/
void Simulation::run(int argc, char **argv)
{
    lastScheduledChangeGeneration.reset();
    paramManager.setDefaults();
    paramManager.registerConfigFile(argc > 1 ? argv[1] : "biosim4.ini");
    paramManager.updateFromConfigFile(0);
    paramManager.checkParameters();

    output.printSensorsActions();
    initializeWorld();

    unsigned generation = 0;
    buildPopulation(generators.front(), {});
    runMode = RunMode::RUN;
    unsigned murderCount;
    std::exception_ptr generationError;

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
                if (paramManager.reloadFromConfigFile(generation + 1, people)) {
                    lastScheduledChangeGeneration = generation + 1;
                }
                try {
                    unsigned numberSurvivors = spawnNewGeneration(generation, murderCount, generator);
                    if (numberSurvivors > 0 && (generation % params.genomeAnalysisStride == 0)) {
                        output.displaySampleGenomes(people, params.population, params.displaySampleGenomes);
                    }
                    if (numberSurvivors == 0) {
                        lastScheduledChangeGeneration.reset();
                        generation = 0;  // start over
                    } else {
                        ++generation;
                    }
                } catch (const std::invalid_argument &) {
                    // Leave the OpenMP region before propagating an invalid generation configuration.
                    generationError = std::current_exception();
                    runMode = RunMode::ABORT;
                }
            }
        }
    }
    if (generationError) {
        std::rethrow_exception(generationError);
    }
    output.displaySampleGenomes(people, params.population, 3); // final report, for debugging

    std::cout << "Simulator exit." << std::endl;

}

} // end namespace BS
