#include "../include/people.h"
#include "../../common/include/grid.h"
#include "../../common/include/random.h"

#include <array>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

namespace BS {

TEST_CASE("Draining the move queue keeps grid occupancy and individuals in sync", "[People]")
{
    Grid grid;
    grid.init(5, 4);
    People people{grid};
    people.init(2);

    const Coord firstStart{1, 1};
    const Coord secondStart{3, 1};
    const Coord destination{2, 1};

    Individual &first = people[1];
    first.index = 1;
    first.loc = firstStart;
    first.alive = true;
    grid.set(firstStart, first.index);

    Individual &second = people[2];
    second.index = 2;
    second.loc = secondStart;
    second.alive = true;
    grid.set(secondStart, second.index);

    people.queueForMove(first, destination);
    CHECK(first.loc == firstStart);
    CHECK(grid.isEmptyAt(destination));

    SECTION("An accepted move updates the individual and both cells")
    {
        people.drainMoveQueue();

        CHECK(grid.isEmptyAt(firstStart));
        REQUIRE(grid.at(destination) == first.index);
        CHECK(first.loc == destination);
        CHECK(first.lastMoveDir == Compass::E);
        CHECK(people.findIndividual(destination) == &first);
    }

    SECTION("The first queued move wins when two individuals target the same cell")
    {
        people.queueForMove(second, destination);
        people.drainMoveQueue();

        CHECK(grid.isEmptyAt(firstStart));
        REQUIRE(grid.at(destination) == first.index);
        CHECK(first.loc == destination);
        CHECK(people.findIndividual(destination) == &first);
        REQUIRE(grid.at(secondStart) == second.index);
        CHECK(second.loc == secondStart);
        CHECK(people.findIndividual(secondStart) == &second);
    }
}

TEST_CASE("People finds only a living individual at the requested coordinate", "[People][AgentLookup]")
{
    Grid grid;
    grid.init(5, 4);
    People people{grid};
    people.init(2);

    const Coord activeLoc{1, 1};
    auto &active = people[1];
    active.index = 1;
    active.loc = activeLoc;
    active.alive = true;
    REQUIRE(grid.set(activeLoc, active.index));

    const Coord deadLoc{2, 1};
    auto &dead = people[2];
    dead.index = 2;
    dead.loc = deadLoc;
    dead.alive = false;
    REQUIRE(grid.set(deadLoc, dead.index));

    const Coord barrierLoc{3, 1};
    const Coord unknownIndexLoc{4, 1};
    const Coord staleLoc{1, 2};
    REQUIRE(grid.setBarrier(barrierLoc));
    REQUIRE(grid.set(unknownIndexLoc, 27));
    REQUIRE(grid.set(staleLoc, active.index));

    const People &constPeople = people;
    CHECK(people.findIndividual(activeLoc) == &active);
    CHECK(constPeople.findIndividual(activeLoc) == &active);

    const std::array<Coord, 9> noAgent{{
        {0, 0}, {-1, 1}, {1, -1}, {5, 1}, {1, 4},
        deadLoc, barrierLoc, unknownIndexLoc, staleLoc,
    }};
    for (Coord loc : noAgent) {
        CAPTURE(loc.x, loc.y);
        CHECK(people.findIndividual(loc) == nullptr);
        CHECK(constPeople.findIndividual(loc) == nullptr);
    }
}

TEST_CASE("Out-of-bounds moves leave the agent and its occupied cell in place", "[People][AgentMovement]")
{
    Grid grid;
    grid.init(5, 4);
    People people{grid};
    people.init(1);

    const Coord start{1, 1};
    auto &individual = people[1];
    individual.index = 1;
    individual.loc = start;
    individual.lastMoveDir = Compass::N;
    individual.alive = true;
    REQUIRE(grid.set(start, individual.index));

    const std::array<Coord, 4> outside{{{-1, 1}, {1, -1}, {5, 1}, {1, 4}}};
    for (Coord loc : outside) {
        CAPTURE(loc.x, loc.y);
        CHECK_FALSE(people.canMoveTo(loc));
        people.queueForMove(individual, loc);
        people.drainMoveQueue();
        CHECK(individual.loc == start);
        CHECK(individual.lastMoveDir == Compass::N);
        CHECK(people.findIndividual(start) == &individual);
    }

    const Coord destination{2, 1};
    CHECK(people.canMoveTo(destination));
    people.queueForMove(individual, destination);
    people.drainMoveQueue();
    CHECK(people.findIndividual(start) == nullptr);
    CHECK(people.findIndividual(destination) == &individual);
    CHECK(individual.lastMoveDir == Compass::E);
}

TEST_CASE("A queued move cannot clear a source cell that now belongs to another agent",
          "[People][AgentMovement]")
{
    Grid grid;
    grid.init(5, 4);
    People people{grid};
    people.init(2);

    const Coord start{1, 1};
    const Coord destination{2, 1};
    auto &first = people[1];
    first.index = 1;
    first.loc = start;
    first.lastMoveDir = Compass::N;
    first.alive = true;
    REQUIRE(grid.set(start, first.index));
    people.queueForMove(first, destination);

    auto &second = people[2];
    second.index = 2;
    second.loc = start;
    second.alive = true;
    REQUIRE(grid.set(start, second.index));

    people.drainMoveQueue();
    CHECK(people.findIndividual(start) == &second);
    CHECK(people.findIndividual(destination) == nullptr);
    CHECK(first.loc == start);
    CHECK(first.lastMoveDir == Compass::N);
}

TEST_CASE("Each population drains its own queues against its own grid", "[People]")
{
    Grid firstGrid;
    firstGrid.init(5, 4);
    People firstPopulation{firstGrid};
    firstPopulation.init(1);

    Grid secondGrid;
    secondGrid.init(5, 4);
    People secondPopulation{secondGrid};
    secondPopulation.init(1);

    const Coord start{1, 1};
    const Coord destination{2, 1};

    Individual &first = firstPopulation[1];
    first.index = 1;
    first.loc = start;
    first.alive = true;
    firstGrid.set(start, first.index);

    Individual &second = secondPopulation[1];
    second.index = 1;
    second.loc = start;
    second.alive = true;
    secondGrid.set(start, second.index);

    firstPopulation.queueForMove(first, destination);
    secondPopulation.queueForDeath(second);

    firstPopulation.drainMoveQueue();
    CHECK(first.loc == destination);
    CHECK(firstGrid.isEmptyAt(start));
    CHECK(firstGrid.at(destination) == first.index);
    CHECK(second.loc == start);
    CHECK(secondGrid.at(start) == second.index);
    CHECK(secondGrid.isEmptyAt(destination));
    CHECK(second.alive);

    secondPopulation.drainDeathQueue();
    CHECK_FALSE(second.alive);
    CHECK(secondGrid.isEmptyAt(start));
    CHECK(secondPopulation.deathQueueSize() == 0);
    CHECK(first.alive);
    CHECK(first.loc == destination);
    CHECK(firstGrid.at(destination) == first.index);
}

TEST_CASE("People handles deferred deaths and supports const lookups", "[People]")
{
    Grid grid;
    grid.init(5, 4);
    People people{grid};
    people.init(2);

    const Coord start{1, 1};
    Individual &individual = people[2];
    individual.index = 2;
    individual.loc = start;
    individual.alive = true;
    REQUIRE(grid.set(start, individual.index));

    SECTION("An individual killed before the move queue drains stays out of the grid")
    {
        const Coord destination{2, 1};
        people.queueForMove(individual, destination);
        people.queueForDeath(individual);

        people.drainDeathQueue();
        people.drainMoveQueue();

        CHECK_FALSE(individual.alive);
        CHECK(individual.loc == start);
        CHECK(grid.isEmptyAt(start));
        CHECK(grid.isEmptyAt(destination));
    }

    SECTION("The same living individual can be queued for death twice")
    {
        people.queueForDeath(individual);
        people.queueForDeath(individual);

        CHECK(people.deathQueueSize() == 2);
        CHECK(individual.alive);
        CHECK(grid.at(start) == individual.index);

        people.drainDeathQueue();

        CHECK(people.deathQueueSize() == 0);
        CHECK_FALSE(individual.alive);
        CHECK(grid.isEmptyAt(start));
    }

    SECTION("Const coordinate and index lookups return the same individual")
    {
        const People &constPeople = people;

        CHECK(constPeople.findIndividual(start) == &individual);
        CHECK(&constPeople[individual.index] == &individual);
    }
}

TEST_CASE("People samples its own genomes with the selected comparison method", "[People][GeneticDiversity]")
{
    Grid grid;
    People people{grid};
    RandomUintGenerator generator;
    generator.initialize(true, 12345);
    const auto method = GenomeComparisonMethod::JaroWinkler;

    CHECK(people.geneticDiversity(method, generator) == 0.0f);
    people.init(1);
    CHECK(people.geneticDiversity(method, generator) == 0.0f);

    people.init(2);

    people[1].genome = std::make_shared<Genome>();
    people[1].genome->add(Gene{SENSOR, 0, ACTION, 0, 0});
    people[2].genome = std::make_shared<Genome>();
    people[2].genome->add(Gene{SENSOR, 0, ACTION, 0, 1});

    CHECK(people.geneticDiversity(method, generator) == 1.0f);
    CHECK(people.geneticDiversity(GenomeComparisonMethod::HammingBytes, generator) == 1.0f);
    CHECK(people.geneticDiversity(GenomeComparisonMethod::HammingBits, generator)
          == Catch::Approx(2.0 / (8 * sizeof(Gene))));
}

TEST_CASE("People estimates mean genome length using 100 draws from the stored population",
          "[People][AverageGenomeLength]")
{
    Grid grid;
    People people{grid};
    RandomUintGenerator generator;
    generator.initialize(true, 12345);
    auto expectedGenerator = generator;

    CHECK(people.averageGenomeLength(generator) == 0.0f);
    CHECK(generator() == expectedGenerator());

    people.init(2);
    const Gene gene{SENSOR, 0, ACTION, 0, 0};
    people[1].alive = true;
    people[1].genome = std::make_shared<Genome>();
    people[1].genome->add(gene);
    people[2].alive = false;
    people[2].genome = std::make_shared<Genome>();
    people[2].genome->add(gene);
    people[2].genome->add(gene);

    // The sampled index is also the genome length in this population.
    unsigned expectedSum = 0;
    for (unsigned draw = 0; draw < 100; ++draw) {
        expectedSum += expectedGenerator(1, 2);
    }
    CHECK(people.averageGenomeLength(generator) == Catch::Approx(expectedSum / 100.0));
    CHECK(generator() == expectedGenerator());
}

} // namespace BS
