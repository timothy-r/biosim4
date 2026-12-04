#pragma once

#include <memory>
#include <utility>
#include <vector>

#include "common/include/grid.h"
#include "common/include/random.h"
#include "domain/include/individual.h"
#include "domain/include/people.h"
#include "domain/include/signals.h"
#include "imageWriter.h"
#include "params.h"

namespace BS {

class Simulation {
public:
    void run(int argc, char **argv);

private:
    enum class RunMode { STOP, RUN, PAUSE, ABORT };

    void stepIndividual(Individual &individual, unsigned simStep);
    void endOfStep(unsigned simStep, unsigned generation);
    void endOfGeneration(unsigned generation);

    static void initializeRandomPopulation();
    static void initializeNewGeneration(const std::vector<std::shared_ptr<Genome>> &parentGenomes);
    static unsigned spawnNewGeneration(unsigned generation, unsigned murderCount);
    static std::pair<bool, float> passedSurvivalCriterion(const Individual &individual, unsigned challenge);

    friend struct SimulationGenerationTestAccess;

    RunMode runMode = RunMode::STOP;
    ImageWriter imageWriter;
};

// Survival challenge identifiers used by the configuration and simulation.
constexpr unsigned CHALLENGE_CIRCLE = 0;
constexpr unsigned CHALLENGE_RIGHT_HALF = 1;
constexpr unsigned CHALLENGE_RIGHT_QUARTER = 2;
constexpr unsigned CHALLENGE_STRING = 3;
constexpr unsigned CHALLENGE_CENTER_WEIGHTED = 4;
constexpr unsigned CHALLENGE_CENTER_UNWEIGHTED = 40;
constexpr unsigned CHALLENGE_CORNER = 5;
constexpr unsigned CHALLENGE_CORNER_WEIGHTED = 6;
constexpr unsigned CHALLENGE_MIGRATE_DISTANCE = 7;
constexpr unsigned CHALLENGE_CENTER_SPARSE = 8;
constexpr unsigned CHALLENGE_LEFT_EIGHTH = 9;
constexpr unsigned CHALLENGE_RADIOACTIVE_WALLS = 10;
constexpr unsigned CHALLENGE_AGAINST_ANY_WALL = 11;
constexpr unsigned CHALLENGE_TOUCH_ANY_WALL = 12;
constexpr unsigned CHALLENGE_EAST_WEST_EIGHTHS = 13;
constexpr unsigned CHALLENGE_NEAR_BARRIER = 14;
constexpr unsigned CHALLENGE_PAIRS = 15;
constexpr unsigned CHALLENGE_LOCATION_SEQUENCE = 16;
constexpr unsigned CHALLENGE_ALTRUISM = 17;
constexpr unsigned CHALLENGE_ALTRUISM_SACRIFICE = 18;

// Shared state used by the simulator, generation tests, and reporting.
extern ParamManager paramManager;
extern const Params &p;
extern Grid grid;
extern Signals signals;
extern People people;

extern RandomUintGenerator randomUint;
#pragma omp threadprivate(randomUint)

} // namespace BS
