#include "../src/simulation.h"
#include "../src/simulator.h"
#include "../src/common/include/gridBuilder.h"
#include "../src/domain/include/individualBuilder.h"

#include <array>

#include <catch2/catch_test_macros.hpp>

namespace BS {

namespace {
constexpr uint16_t population = 3;

const Params generationParams = [] {
    Params params{};
    params.sizeX = 12;
    params.sizeY = 8;
    params.population = population;
    params.signalLayers = 2;
    params.challenge = CHALLENGE_RIGHT_HALF;
    params.barrierType = GridBuilder::vertical_bar;
    params.genomeInitialLengthMin = 4;
    params.genomeInitialLengthMax = 4;
    params.genomeMaxLength = 8;
    params.maxNumberNeurons = 4;
    params.longProbeDistance = 7;
    params.responsivenessCurveKFactor = 2;
    return params;
}();
} // namespace

RandomUintGenerator randomUint;
Grid grid;
Signals signals{grid};
People people{grid};
const Params &p = generationParams;

struct SimulationGenerationTestAccess {
    static void initializeNewGeneration(const std::vector<std::shared_ptr<Genome>> &parents)
    {
        Simulation::initializeNewGeneration(parents);
    }

    static unsigned spawnNewGeneration(unsigned generation, unsigned murderCount)
    {
        return Simulation::spawnNewGeneration(generation, murderCount);
    }
};

namespace {

struct EpochReport {
    unsigned generation;
    unsigned survivors;
    unsigned murderCount;
};

std::vector<EpochReport> epochReports;

void resetGenerationWorld()
{
    grid.init(p.signalLayers, p.sizeX, p.sizeY);
    grid.zeroFill();
    signals.init(p.signalLayers);
    people.init(p.population);
    randomUint.initialize(true, 12345);
    epochReports.clear();
}

} // namespace

void appendEpochLog(unsigned generation, unsigned survivors, unsigned murderCount)
{
    epochReports.push_back({generation, survivors, murderCount});
}

TEST_CASE("New generation rebuilds occupancy and clears all signal layers", "[Generation]")
{
    resetGenerationWorld();

    const Coord oldLocation{0, 0};
    const Coord oldBarrier{0, 1};
    const Coord newBarrier{6, 2};
    REQUIRE(grid.set(oldLocation, 1));
    REQUIRE(grid.setBarrier(oldBarrier));
    people[1].index = 1;
    people[1].loc = oldLocation;
    people[1].alive = true;
    people[1].age = 17;
    signals.increment(0, oldLocation);
    signals.increment(1, oldLocation);

    auto parent = std::make_shared<Genome>();
    parent->add(Gene{SENSOR, LOC_X, ACTION, MOVE_Y, 8192});
    SimulationGenerationTestAccess::initializeNewGeneration({parent});
    CHECK(epochReports.empty());

    CHECK_FALSE(grid.isBarrierAt(oldBarrier));
    CHECK(grid.isBarrierAt(newBarrier));
    std::array<unsigned, population + 1> appearances{};
    for (int16_t x = 0; x < grid.sizeX(); ++x) {
        for (int16_t y = 0; y < grid.sizeY(); ++y) {
            const Coord loc{x, y};
            CHECK(signals.getMagnitude(0, loc) == 0);
            CHECK(signals.getMagnitude(1, loc) == 0);
            if (grid.isOccupiedAt(loc)) {
                const auto index = grid.at(loc);
                REQUIRE(index < appearances.size());
                ++appearances[index];
                CHECK(people[index].loc == loc);
            }
        }
    }

    for (uint16_t index = 1; index <= p.population; ++index) {
        const Individual &individual = people[index];
        CHECK(appearances[index] == 1);
        CHECK(individual.index == index);
        CHECK(individual.alive);
        CHECK(individual.age == 0);
        REQUIRE(individual.genome);
        CHECK(individual.genome->genes() == parent->genes());
    }
}

TEST_CASE("Simulation breeds eligible survivors or restarts after extinction", "[Generation]")
{
    resetGenerationWorld();

    auto parentGenome = std::make_shared<Genome>();
    parentGenome->add(Gene{SENSOR, LOC_X, ACTION, MOVE_Y, 8192});
    auto outsideGenome = std::make_shared<Genome>();
    outsideGenome->add(Gene{SENSOR, LOC_Y, ACTION, MOVE_X, 8192});
    auto unwiredGenome = std::make_shared<Genome>();
    unwiredGenome->add(Gene{SENSOR, LOC_X, NEURON, 0, 8192});

    const Coord survivorLoc{9, 2};
    const Coord outsideLoc{1, 2};
    const Coord unwiredLoc{10, 2};
    people[1].initialize(1, survivorLoc, parentGenome, Dir{Compass::N}, 7, 4);
    people[2].initialize(2, outsideLoc, outsideGenome, Dir{Compass::N}, 7, 4);
    people[3].initialize(3, unwiredLoc, unwiredGenome, Dir{Compass::N}, 7, 4);
    REQUIRE(grid.set(survivorLoc, 1));
    REQUIRE(grid.set(outsideLoc, 2));
    REQUIRE(grid.set(unwiredLoc, 3));
    REQUIRE(people[3].nnet.connections.empty());
    signals.increment(0, survivorLoc);
    signals.increment(1, survivorLoc);

    const auto spawnAndCheckReport = [](unsigned expectedSurvivors) {
        constexpr unsigned generation = 7;
        constexpr unsigned murderCount = 2;

        CHECK(SimulationGenerationTestAccess::spawnNewGeneration(generation, murderCount) == expectedSurvivors);
        REQUIRE(epochReports.size() == 1);
        CHECK(epochReports.front().generation == generation);
        CHECK(epochReports.front().survivors == expectedSurvivors);
        CHECK(epochReports.front().murderCount == murderCount);
    };

    SECTION("Only a living individual in the survival region with working wiring breeds")
    {
        spawnAndCheckReport(1);

        for (uint16_t index = 1; index <= p.population; ++index) {
            const auto &genome = people[index].genome;
            REQUIRE(genome);
            CHECK(genome != parentGenome);
            CHECK(genome->genes() == parentGenome->genes());
        }
    }

    SECTION("With no eligible parents, a random population is initialized")
    {
        people[1].alive = false;
        REQUIRE(grid.set(survivorLoc, Grid::EMPTY));

        spawnAndCheckReport(0);

        for (uint16_t index = 1; index <= p.population; ++index) {
            REQUIRE(people[index].genome);
            CHECK(people[index].genome->size() == p.genomeInitialLengthMin);
        }
    }

    CHECK(signals.getMagnitude(0, survivorLoc) == 0);
    CHECK(signals.getMagnitude(1, survivorLoc) == 0);
    CHECK(grid.isBarrierAt(Coord{6, 2}));
    for (uint16_t index = 1; index <= p.population; ++index) {
        const Individual &individual = people[index];
        CHECK(individual.alive);
        CHECK(individual.age == 0);
        CHECK(individual.index == index);
        REQUIRE(grid.isInBounds(individual.loc));
        CHECK(grid.at(individual.loc) == index);
    }
}

TEST_CASE("Spawn headings use the builder's seeded generator", "[IndividualBuilder]")
{
    Grid firstGrid;
    firstGrid.init(0, 5, 3);
    Grid secondGrid;
    secondGrid.init(0, 5, 3);

    RandomUintGenerator firstGenerator;
    firstGenerator.initialize(true, 12345);
    RandomUintGenerator secondGenerator;
    secondGenerator.initialize(true, 12345);
    GenomeBuilder firstGenomeBuilder{firstGenerator, 4, 4, 8, 0.0, 0.0, 0.5, false, false};
    GenomeBuilder secondGenomeBuilder{secondGenerator, 4, 4, 8, 0.0, 0.0, 0.5, false, false};
    IndividualBuilder firstBuilder{firstGenerator, firstGrid, firstGenomeBuilder, 7, 8};
    IndividualBuilder secondBuilder{secondGenerator, secondGrid, secondGenomeBuilder, 7, 8};

    randomUint.initialize(true, 54321);
    auto expectedGlobal = randomUint;

    Individual first;
    Individual second;
    firstBuilder.initIndividual(first, 1);
    secondBuilder.initIndividual(second, 1);

    CHECK(first.lastMoveDir != Compass::CENTER);
    CHECK(second.lastMoveDir == first.lastMoveDir);
    CHECK(randomUint() == expectedGlobal());

    auto parent = std::make_shared<Genome>();
    parent->add(Gene{SENSOR, LOC_X, ACTION, MOVE_Y, 8192});
    REQUIRE(firstGrid.set(first.loc, Grid::EMPTY));
    REQUIRE(secondGrid.set(second.loc, Grid::EMPTY));
    firstBuilder.reinitIndividual(first, 1, {parent});
    secondBuilder.reinitIndividual(second, 1, {parent});

    CHECK(first.lastMoveDir != Compass::CENTER);
    CHECK(second.lastMoveDir == first.lastMoveDir);
    CHECK(randomUint() == expectedGlobal());
}

} // namespace BS
