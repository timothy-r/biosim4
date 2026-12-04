#pragma once

#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "../../common/include/grid.h"
#include "../../common/include/random.h"
#include "../../domain/include/individual.h"
#include "../../domain/include/people.h"
#include "../../domain/include/signals.h"
#include "paramManager.h"

namespace BS {

class SimulationOutput;

class Simulation {
public:
    // The output object must outlive the simulation.
    explicit Simulation(SimulationOutput &output);
    Simulation(const Simulation &) = delete;
    Simulation &operator=(const Simulation &) = delete;

    void run(int argc, char **argv);

private:
    enum class RunMode { STOP, RUN, PAUSE, ABORT };

    void initializeWorld();
    void stepIndividual(Individual &individual, unsigned simStep, RandomUintGenerator &generator);
    void endOfStep(unsigned simStep, unsigned generation, RandomUintGenerator &generator);
    void endOfGeneration(unsigned generation);
    bool shouldSaveVideo(unsigned generation) const;

    void buildPopulation(RandomUintGenerator &generator,
                         const std::vector<std::shared_ptr<Genome>> &parentGenomes);
    unsigned spawnNewGeneration(unsigned generation, unsigned murderCount, RandomUintGenerator &generator);

    friend struct SimulationGenerationTestAccess;

    RunMode runMode = RunMode::STOP;
    std::optional<unsigned> lastScheduledChangeGeneration;
    ParamManager paramManager;
    const Params &params{paramManager.getParamRef()};
    Grid grid;
    Signals signals{grid};
    People people{grid};
    std::vector<RandomUintGenerator> generators;
    SimulationOutput &output;
};

} // namespace BS
