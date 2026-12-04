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

    void prepareGeneration(RandomUintGenerator &generator);
    void initializeRandomPopulation(RandomUintGenerator &generator);
    void initializeNewGeneration(const std::vector<std::shared_ptr<Genome>> &parentGenomes, RandomUintGenerator &generator);
    unsigned spawnNewGeneration(unsigned generation, unsigned murderCount, RandomUintGenerator &generator);
    std::pair<bool, float> passedSurvivalCriterion(const Individual &individual, unsigned challenge) const;

    // Survival challenge identifiers used by the configuration and simulation.
    static constexpr unsigned CHALLENGE_CIRCLE = 0;
    static constexpr unsigned CHALLENGE_RIGHT_HALF = 1;
    static constexpr unsigned CHALLENGE_RIGHT_QUARTER = 2;
    static constexpr unsigned CHALLENGE_STRING = 3;
    static constexpr unsigned CHALLENGE_CENTER_WEIGHTED = 4;
    static constexpr unsigned CHALLENGE_CENTER_UNWEIGHTED = 40;
    static constexpr unsigned CHALLENGE_CORNER = 5;
    static constexpr unsigned CHALLENGE_CORNER_WEIGHTED = 6;
    static constexpr unsigned CHALLENGE_MIGRATE_DISTANCE = 7;
    static constexpr unsigned CHALLENGE_CENTER_SPARSE = 8;
    static constexpr unsigned CHALLENGE_LEFT_EIGHTH = 9;
    static constexpr unsigned CHALLENGE_RADIOACTIVE_WALLS = 10;
    static constexpr unsigned CHALLENGE_AGAINST_ANY_WALL = 11;
    static constexpr unsigned CHALLENGE_TOUCH_ANY_WALL = 12;
    static constexpr unsigned CHALLENGE_EAST_WEST_EIGHTHS = 13;
    static constexpr unsigned CHALLENGE_NEAR_BARRIER = 14;
    static constexpr unsigned CHALLENGE_PAIRS = 15;
    static constexpr unsigned CHALLENGE_LOCATION_SEQUENCE = 16;
    static constexpr unsigned CHALLENGE_ALTRUISM = 17;
    static constexpr unsigned CHALLENGE_ALTRUISM_SACRIFICE = 18;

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
