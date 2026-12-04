#include "../include/individualBuilder.h"

#include <catch2/catch_test_macros.hpp>

namespace BS {

TEST_CASE("IndividualBuilder places and respawns individuals in free grid cells", "[IndividualBuilder]")
{
    Grid grid;
    grid.init(0, 5, 3);
    const Coord barrier{1, 1};
    const Coord occupied{4, 2};
    REQUIRE(grid.setBarrier(barrier));
    REQUIRE(grid.set(occupied, 1));

    RandomUintGenerator generator;
    generator.initialize(true, 12345);
    randomUint.initialize(true, 12345); // DirFactory uses the simulation RNG.
    GenomeBuilder genomeBuilder{generator, 4, 4, 8, 0.0, 0.0, 0.5, false, false};
    IndividualBuilder builder{generator, grid, genomeBuilder, 7, 8};
    Individual individual;
    builder.initIndividual(individual, 2);

    REQUIRE(grid.isInBounds(individual.loc));
    CHECK(grid.at(individual.loc) == 2);
    CHECK(grid.isBarrierAt(barrier));
    CHECK(grid.at(occupied) == 1);
    CHECK(individual.index == 2);
    CHECK(individual.alive);
    CHECK(individual.age == 0);
    CHECK(individual.longProbeDist == 7);
    REQUIRE(individual.genome);
    CHECK(individual.genome->size() == 4);

    SECTION("Respawn copies the parent's genome and resets per-life state")
    {
        const auto originalGenome = individual.genome;
        auto parent = std::make_shared<Genome>();
        parent->add(Gene{SENSOR, LOC_X, ACTION, MOVE_Y, 8192});

        // The generation setup clears previous occupancy before placing offspring.
        REQUIRE(grid.set(individual.loc, Grid::EMPTY));
        individual.alive = false;
        individual.age = 20;
        individual.oscPeriod = 12;
        individual.responsiveness = 0.75f;
        individual.longProbeDist = 3;
        individual.challengeBits = 1;

        builder.reinitIndividual(individual, 2, {parent});

        REQUIRE(grid.isInBounds(individual.loc));
        CHECK(grid.at(individual.loc) == 2);
        CHECK(grid.isBarrierAt(barrier));
        CHECK(grid.at(occupied) == 1);
        CHECK(individual.index == 2);
        CHECK(individual.alive);
        CHECK(individual.age == 0);
        CHECK(individual.oscPeriod == 34);
        CHECK(individual.responsiveness == 0.5f);
        CHECK(individual.longProbeDist == 7);
        CHECK(individual.challengeBits == 0);
        REQUIRE(individual.genome);
        CHECK(individual.genome != originalGenome);
        CHECK(individual.genome != parent);
        CHECK(individual.genome->genes() == parent->genes());
        REQUIRE(individual.nnet.connections.size() == 1);
        CHECK(individual.nnet.connections.front() == parent->geneAt(0));
        CHECK(individual.nnet.neurons.empty());
    }
}

} // namespace BS
