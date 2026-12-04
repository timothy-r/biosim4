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
    params.barrierType = GridBuilder::vertical_bar;
    params.genomeInitialLengthMin = 1;
    params.genomeInitialLengthMax = 1;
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

void initializeNewGeneration(const std::vector<std::shared_ptr<Genome>> &parentGenomes, unsigned generation);

void appendEpochLog(unsigned, unsigned, unsigned)
{
    FAIL("Generation initialization wrote an epoch log");
}

TEST_CASE("New generation rebuilds occupancy and clears all signal layers", "[Generation]")
{
    grid.init(p.signalLayers, p.sizeX, p.sizeY);
    signals.init(p.signalLayers);
    people.init(p.population);
    randomUint.initialize(true, 12345);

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
    initializeNewGeneration({parent}, 1);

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
