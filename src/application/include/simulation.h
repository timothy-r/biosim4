#pragma once

#include <exception>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "../../common/include/grid.h"
#include "../../common/include/random.h"
#include "../../domain/include/challenge.h"
#include "../../domain/include/individual.h"
#include "../../domain/include/people.h"
#include "../../domain/include/signals.h"
#include "paramManager.h"
#include "altruismSettingsChange.h"
#include "videoSchedule.h"

namespace BS {

class SimulationOutput;
class SimulationCommands;

class Simulation {
public:
    // The output and optional command queue must outlive the simulation.
    explicit Simulation(SimulationOutput &output, SimulationCommands *commands = nullptr);
    Simulation(const Simulation &) = delete;
    Simulation &operator=(const Simulation &) = delete;

    void run(int argc, char **argv);

private:
    enum class RunMode { STOP, RUN, ABORT };

    struct StepSettings {
        unsigned stepsPerGeneration;
        float populationSensorRadius;
        float signalSensorRadius;
        unsigned shortProbeBarrierDistance;
        GenomeComparisonMethod genomeComparisonMethod;
        unsigned responsivenessCurveKFactor;
        bool killEnable;
        bool recordVideo;
        unsigned displayScale;
        unsigned agentSize;
    };

    void initializeWorld();
    bool reloadSettings(unsigned generation);
    StepSettings stepSettings(unsigned generation) const;
    void runGenerationSteps(unsigned generation, unsigned &murderCount, const StepSettings &settings,
                            RandomUintGenerator &generator);
    void stepIndividual(Individual &individual, unsigned simStep, const StepSettings &settings,
                        RandomUintGenerator &generator);
    void endOfStep(unsigned simStep, unsigned generation, const StepSettings &settings, RandomUintGenerator &generator);
    void endOfGeneration(unsigned generation);
    void advanceGeneration(unsigned &generation, unsigned murderCount, RandomUintGenerator &generator,
                           std::exception_ptr &generationError);
    bool shouldSaveVideo(unsigned generation) const;

    void buildPopulation(RandomUintGenerator &generator,
                         const std::vector<std::shared_ptr<Genome>> &parentGenomes);
    unsigned spawnNewGeneration(unsigned generation, unsigned murderCount, RandomUintGenerator &generator);

    friend struct SimulationGenerationTestAccess;

    RunMode runMode = RunMode::STOP;
    VideoSchedule videoSchedule;
    ParamManager paramManager;
    const Params &params{paramManager.getParamRef()};
    std::unique_ptr<Challenge> activeChallenge;
    AltruismOverrides altruismOverrides;
    std::optional<AltruismSettingsStatus> lastAltruismSettings;
    Grid grid;
    Signals signals{grid};
    People people{grid};
    std::vector<RandomUintGenerator> generators;
    SimulationOutput &output;
    SimulationCommands *commands;
};

} // namespace BS
