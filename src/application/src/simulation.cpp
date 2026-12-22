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
#include "../../domain/include/executeActions.h"
#include "../../domain/include/individualSensorContext.h"
#include "../../domain/include/parentSelector.h"
#include "../include/simulation.h"
#include "../include/simulationCommands.h"
#include "../include/simulationOutput.h"
#include "../include/worldBuilder.h"

namespace BS {

Simulation::Simulation(SimulationOutput &output, SimulationCommands *commands) : output{output}, commands{commands}
{
}

void Simulation::initializeWorld()
{
    activeChallenge = Challenge::fromId(params.challenge);
    generators.resize(params.startup.numThreads);
    generators.front().initialize(params.startup.deterministic, params.startup.RNGSeed);

    grid.init(params.startup.sizeX, params.startup.sizeY);
    signals.init(params.startup.signalLayers);
    people.init(params.startup.population);
    output.startWorld(grid, people);
}

bool Simulation::reloadSettings(unsigned generation)
{
    const auto scheduledChange = paramManager.reloadFromConfigFile(generation, people);
    if (activeChallenge->id() != params.challenge) {
        activeChallenge = Challenge::fromId(params.challenge);
    }
    return scheduledChange;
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
void Simulation::stepIndividual(Individual &indiv, unsigned simStep, const StepSettings &settings,
                                RandomUintGenerator &generator)
{
    ++indiv.age; // for this implementation, tracks simStep
    const IndividualSensorContext sensorContext{
        grid, settings.stepsPerGeneration, settings.populationSensorRadius,
        settings.signalSensorRadius, settings.shortProbeBarrierDistance, SIGNAL_MAX,
        [this](unsigned layer, Coord loc) -> unsigned { return signals.getMagnitude(layer, loc); },
        [this, comparisonMethod = settings.genomeComparisonMethod](const std::shared_ptr<Genome> &genome, Coord loc) {
            if (const Individual *neighbor = people.findIndividual(loc)) {
                return genome->similarity(neighbor->genome, comparisonMethod);
            }
            return 0.0f;
        },
        [&generator]() -> unsigned { return generator(); },
        [this](Sensor sensor, float value) { output.reportInvalidSensorReading(sensor, value); },
    };
    auto actionLevels = indiv.feedForward(simStep, sensorContext);
    executeActions(indiv, actionLevels, people, signals, generator,
                   settings.responsivenessCurveKFactor, settings.killEnable);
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
6. We save the resulting world as an image frame if this generation is scheduled for video.
*/

void Simulation::endOfStep(unsigned simStep, unsigned generation, const StepSettings &settings,
                           RandomUintGenerator &generator)
{
    activeChallenge->recordStep(people, grid, simStep, settings.stepsPerGeneration, generator);

    people.drainDeathQueue();
    people.drainMoveQueue();
    signals.fade(0); // takes layerNum  todo!!!

    if (settings.recordVideo) {
        output.saveVideoFrame(simStep, generation, settings.displayScale, settings.agentSize);
    }
    const bool forceFrame = commands && commands->completeStep();
    const auto altruism = altruismOverrides.values.overlay(params.altruism);
    const bool newRevision = lastAltruismSettings && lastAltruismSettings->revision != altruismOverrides.revision;
    const bool settingsChanged = lastAltruismSettings && !(lastAltruismSettings->values == altruism);
    if (!lastAltruismSettings || newRevision || settingsChanged) {
        const auto effectiveAt = !lastAltruismSettings || newRevision ? StepPosition{generation, simStep}
            : lastAltruismSettings->effectiveAt;
        lastAltruismSettings = AltruismSettingsStatus{altruism, altruismOverrides.revision, effectiveAt};
        output.recordAltruismSettings(*lastAltruismSettings);
    }
    output.publishLiveFrame(generation, simStep, settings.displayScale, settings.agentSize,
                            forceFrame || newRevision || settingsChanged);
}


bool Simulation::shouldSaveVideo(unsigned generation) const
{
    return videoSchedule.shouldRecord(generation, {params.saveVideo, params.videoStride, params.videoSaveFirstFrames});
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
        params.startup.genomeInitialLengthMin,
        params.startup.genomeInitialLengthMax,
        params.startup.genomeMaxLength,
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
    const auto selection = ParentSelector{grid, people}.select(
        *activeChallenge, generation, params.genomeComparisonMethod, generator, altruismOverrides.values.overlay(params.altruism));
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


void Simulation::advanceGeneration(unsigned &generation, unsigned murderCount, RandomUintGenerator &generator,
                                    std::exception_ptr &generationError)
{
    // Finish output with the outgoing settings before applying the next generation's configuration.
    endOfGeneration(generation);

    const unsigned nextGeneration = generation + 1;

    try {
        if (reloadSettings(nextGeneration)) {
            videoSchedule.recordScheduledChange(nextGeneration);
        }
        const auto survivors = spawnNewGeneration(generation, murderCount, generator);
        if (survivors == 0) {
            videoSchedule.reset();
            generation = 0;
            return;
        }

        if (generation % params.genomeAnalysisStride == 0) {
            output.displaySampleGenomes(people, params.startup.population, params.displaySampleGenomes);
        }
        generation = nextGeneration;
    } catch (...) {
        // Leave the OpenMP region before propagating errors from the generation transition.
        generationError = std::current_exception();
        runMode = RunMode::ABORT;
    }
}


Simulation::StepSettings Simulation::stepSettings(unsigned generation) const
{
    return {
        params.stepsPerGeneration,
        params.populationSensorRadius,
        static_cast<float>(params.signalSensorRadius),
        params.shortProbeBarrierDistance,
        params.genomeComparisonMethod,
        params.responsivenessCurveKFactor,
        params.killEnable,
        shouldSaveVideo(generation),
        params.displayScale,
        params.agentSize,
    };
}


// Every worker in the active OpenMP team calls this method for the same generation.
void Simulation::runGenerationSteps(unsigned generation, unsigned &murderCount, const StepSettings &settings,
                                    RandomUintGenerator &generator)
{
    #pragma omp single
    murderCount = 0;

    const auto population = people.populationSize();
    for (unsigned simStep = 0; simStep < settings.stepsPerGeneration; ++simStep) {
        // Index zero is reserved.
        #pragma omp for schedule(auto)
        for (unsigned index = 1; index <= population; ++index) {
            if (people[index].alive) {
                stepIndividual(people[index], simStep, settings, generator);
            }
        }

        #pragma omp single
        {
            murderCount += people.deathQueueSize();
            endOfStep(simStep, generation, settings, generator);
            // The team cannot start another step until this single region ends.
            if (commands && simStep + 1 < settings.stepsPerGeneration
                && !commands->processAtBoundary(altruismOverrides, {generation, simStep + 1})) {
                runMode = RunMode::STOP;
            }
        }
        if (simStep + 1 < settings.stepsPerGeneration && runMode == RunMode::STOP) {
            return;
        }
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
    generators - an independent random number generator for each worker

The threads are:
    main thread - simulator
    stepIndividual() - called by the workers in the simulation loop
    output - records results and captures video frames
********************************************************************************/
void Simulation::run(int argc, char **argv)
{
    struct CloseCommands {
        SimulationCommands *queue;
        ~CloseCommands() { if (queue) queue->close(); }
    } closeCommands{commands};

    videoSchedule.reset();
    altruismOverrides = {};
    lastAltruismSettings.reset();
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
    #pragma omp parallel num_threads(params.startup.numThreads) default(shared)
    {
        const unsigned thread = omp_get_thread_num();
        auto &generator = generators[thread];
        generator.initialize(params.startup.deterministic, params.startup.RNGSeed, thread);

        while (runMode == RunMode::RUN && generation < params.maxGenerations) { // generation loop
            const auto settings = stepSettings(generation);
            runGenerationSteps(generation, murderCount, settings, generator);
            #pragma omp single
            {
                if (runMode == RunMode::RUN) {
                    advanceGeneration(generation, murderCount, generator, generationError);
                    // Finish any rollover before applying commands from the final step.
                    if (commands && runMode == RunMode::RUN && generation < params.maxGenerations
                        && !commands->processAtBoundary(altruismOverrides, {generation, 0})) {
                        runMode = RunMode::STOP;
                    }
                }
            }
        }
    }
    if (generationError) {
        std::rethrow_exception(generationError);
    }
    const bool stopped = runMode == RunMode::STOP;
    if (!stopped) {
        output.displaySampleGenomes(people, params.startup.population, 3); // final report, for debugging
    }
    output.finishRun(stopped);
    if (commands) {
        commands->close(stopped ? CommandResult::Stopped : CommandResult::Finished);
    }
    std::cout << "Simulator exit." << std::endl;

}

} // end namespace BS
