#include "../include/challenge.h"
#include "../include/individual.h"
#include "../include/people.h"
#include "../../common/include/grid.h"
#include "../../common/include/random.h"

#include <array>
#include <limits>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

namespace BS {
namespace {

class ChallengeFixture {
protected:
    ChallengeFixture()
    {
        grid.init(12, 8);
        individual.alive = true;
    }

    std::pair<bool, float> evaluate(Challenge::Id id) const
    {
        return Challenge::fromId(id)->evaluate(individual, grid);
    }

    Grid grid;
    Individual individual;
};

} // namespace

TEST_CASE("Challenge accepts the configured IDs and rejects unknown IDs", "[Domain][Challenge]")
{
    for (unsigned id = 0; id <= 18; ++id) {
        CAPTURE(id);
        const auto challenge = Challenge::fromId(id);
        REQUIRE(challenge != nullptr);
        CHECK(Challenge::supports(id));
        CHECK(challenge->id() == id);
    }

    const auto unweighted = Challenge::fromId(40);
    REQUIRE(unweighted != nullptr);
    CHECK(unweighted->id() == Challenge::CenterUnweighted);
    for (unsigned id = 19; id < 40; ++id) {
        CAPTURE(id);
        CHECK(Challenge::fromId(id) == nullptr);
        CHECK_FALSE(Challenge::supports(id));
    }
    CHECK(Challenge::fromId(41) == nullptr);
    CHECK(Challenge::fromId(std::numeric_limits<unsigned>::max()) == nullptr);
}

TEST_CASE_METHOD(ChallengeFixture, "Circle survival includes its radius and grades distance from the center",
                 "[Domain][Challenge][Survival]")
{
    individual.loc = {4, 2};
    auto [inside, weight] = evaluate(Challenge::Circle);
    CHECK(inside);
    CHECK(weight == Catch::Approx(2.0 / 3.0));

    individual.loc = {6, 2};
    CHECK(evaluate(Challenge::Circle) == std::make_pair(true, 0.0f));

    individual.loc = {7, 2};
    CHECK_FALSE(evaluate(Challenge::Circle).first);
}

TEST_CASE_METHOD(ChallengeFixture, "Neighbor-count survival accepts one or more nearby agents",
                 "[Domain][Challenge][Survival][NeighborCount]")
{
    individual.loc = {5, 3};
    REQUIRE(grid.set(individual.loc, 1));
    bool survives = false;

    SECTION("An isolated agent fails")
    {
    }
    SECTION("One orthogonal neighbor is enough")
    {
        REQUIRE(grid.set({6, 3}, 2));
        survives = true;
    }
    SECTION("One diagonal neighbor is enough")
    {
        REQUIRE(grid.set({6, 4}, 2));
        survives = true;
    }
    SECTION("Two neighbors also qualify")
    {
        REQUIRE(grid.set({6, 3}, 2));
        REQUIRE(grid.set({6, 4}, 3));
        survives = true;
    }
    SECTION("A barrier and an agent outside the radius do not count")
    {
        REQUIRE(grid.setBarrier({6, 3}));
        REQUIRE(grid.set({7, 3}, 2));
    }

    const auto result = evaluate(Challenge::NeighborCount);
    CHECK(result.first == survives);
    CHECK(result.second == (survives ? 1.0f : 0.0f));
}

TEST_CASE_METHOD(ChallengeFixture, "Neighbor-count survival excludes an agent on the border",
                 "[Domain][Challenge][Survival][NeighborCount]")
{
    individual.loc = {0, 3};
    REQUIRE(grid.set(individual.loc, 1));
    REQUIRE(grid.set({1, 3}, 2));

    const auto result = evaluate(Challenge::NeighborCount);
    CHECK_FALSE(result.first);
    CHECK(result.second == 0.0f);
}

TEST_CASE_METHOD(ChallengeFixture, "Weighted center survival accepts the center and excludes dead individuals",
                 "[Domain][Challenge][Survival]")
{
    individual.loc = {6, 4};
    CHECK(evaluate(Challenge::CenterWeighted) == std::make_pair(true, 1.0f));

    individual.loc = {8, 4};
    CHECK(evaluate(Challenge::CenterWeighted) == std::make_pair(true, 0.5f));

    individual.alive = false;
    CHECK_FALSE(evaluate(Challenge::CenterWeighted).first);
}

TEST_CASE_METHOD(ChallengeFixture, "Against-wall survival recognizes every edge of the rectangular arena",
                 "[Domain][Challenge][Survival]")
{
    const std::array<Coord, 4> edges{{{0, 3}, {11, 3}, {5, 0}, {5, 7}}};

    for (Coord edge : edges) {
        individual.loc = edge;
        CHECK(evaluate(Challenge::AgainstAnyWall).first);
    }
    individual.loc = {5, 3};
    CHECK_FALSE(evaluate(Challenge::AgainstAnyWall).first);
}

TEST_CASE_METHOD(ChallengeFixture, "Survival criteria use the initialized grid dimensions",
                 "[Domain][Challenge][Survival][GridDimensions]")
{
    grid.init(8, 6);

    individual.loc = {5, 2};
    CHECK(evaluate(Challenge::RightHalf).first);

    individual.loc = {4, 3};
    CHECK(evaluate(Challenge::CenterWeighted) == std::make_pair(true, 1.0f));

    individual.loc = {7, 2};
    CHECK(evaluate(Challenge::AgainstAnyWall).first);
    individual.loc = {3, 5};
    CHECK(evaluate(Challenge::AgainstAnyWall).first);
}

TEST_CASE_METHOD(ChallengeFixture, "Barrier survival uses the nearest center on the grid",
                 "[Domain][Challenge][Survival]")
{
    REQUIRE(grid.addBarrierCenter({0, 0}));
    REQUIRE(grid.addBarrierCenter({8, 2}));
    individual.loc = {5, 2};

    CHECK(evaluate(Challenge::NearBarrier) == std::make_pair(true, 0.5f));

    individual.loc = {0, 7};
    CHECK_FALSE(evaluate(Challenge::NearBarrier).first);
}

TEST_CASE_METHOD(ChallengeFixture, "Pairs survival requires a partner without other neighbors",
                 "[Domain][Challenge][Survival][GridQueries]")
{
    individual.loc = {4, 3};
    REQUIRE(grid.set(individual.loc, 1));

    bool qualifies = false;
    SECTION("A lone agent has no partner") {}
    SECTION("An isolated diagonal pair qualifies")
    {
        REQUIRE(grid.set({5, 4}, 2));
        qualifies = true;
    }
    SECTION("A partner with another neighbor disqualifies the pair")
    {
        REQUIRE(grid.set({5, 3}, 2));
        REQUIRE(grid.set({6, 3}, 3));
    }
    SECTION("An agent with two neighbors does not qualify")
    {
        REQUIRE(grid.set({4, 4}, 2));
        REQUIRE(grid.set({5, 3}, 3));
    }

    const auto result = evaluate(Challenge::Pairs);
    CHECK(result.first == qualifies);
    CHECK(result.second == (qualifies ? 1.0f : 0.0f));
}

TEST_CASE_METHOD(ChallengeFixture, "Migration survival scales distance from birth by the longer world dimension",
                 "[Domain][Challenge][Survival]")
{
    auto genome = std::make_shared<Genome>();
    genome->add(Gene{SENSOR, LOC_X, ACTION, MOVE_Y, 8192});
    individual.initialize(1, {4, 2}, genome, Dir{Compass::N}, 4, 4);
    CHECK(evaluate(Challenge::MigrateDistance) == std::make_pair(true, 0.0f));

    individual.loc = {4, 5};
    CHECK(evaluate(Challenge::MigrateDistance) == std::make_pair(true, 0.25f));
}

TEST_CASE("Radioactive walls switch at mid-generation and draw only for exposed living agents",
          "[Domain][Challenge][Survival]")
{
    constexpr unsigned stepsPerGeneration = 5;
    unsigned step = 0;
    bool east = false;
    SECTION("The west wall is active on the last step before halfway")
    {
        step = 1;
    }
    SECTION("The east wall takes over at halfway")
    {
        step = 2;
        east = true;
    }

    Grid grid;
    grid.init(12, 8);
    People people{grid};
    people.init(5);
    const auto place = [&](uint16_t index, int distance, bool alive) {
        auto &individual = people[index];
        individual.index = index;
        individual.loc = {static_cast<int16_t>(east ? 11 - distance : distance), 3};
        individual.alive = alive;
        if (alive) {
            REQUIRE(grid.set(individual.loc, index));
        }
    };
    place(1, 0, true);
    place(2, 1, false);
    place(3, 2, true);
    place(4, 6, true);
    place(5, 11, true);

    RandomUintGenerator generator;
    generator.initialize(true, 12345);
    auto expectedGenerator = generator;
    expectedGenerator(); // Draw for the individual at the active wall.
    const bool secondLivingAgentDies = expectedGenerator() / static_cast<float>(RANDOM_UINT_MAX) < 0.5f;

    const auto challenge = Challenge::fromId(Challenge::RadioactiveWalls);
    challenge->recordStep(people, grid, step, stepsPerGeneration, generator);
    CHECK(generator() == expectedGenerator());
    CHECK(people.deathQueueSize() == (secondLivingAgentDies ? 2U : 1U));
    CHECK(people[1].alive);
    CHECK(people[3].alive);
    CHECK(grid.at(people[1].loc) == 1);

    people.drainDeathQueue();
    CHECK_FALSE(people[1].alive);
    CHECK(grid.isEmptyAt(people[1].loc));
    CHECK(people[3].alive == !secondLivingAgentDies);
    CHECK(people[4].alive);
    CHECK(people[5].alive);
}

TEST_CASE("Location sequence records one barrier visit per step in order",
          "[Domain][Challenge][Survival]")
{
    Grid grid;
    grid.init(40, 12);
    REQUIRE(grid.addBarrierCenter({5, 5}));
    REQUIRE(grid.addBarrierCenter({10, 5}));
    REQUIRE(grid.addBarrierCenter({30, 5}));

    People people{grid};
    people.init(2);
    auto &individual = people[1];
    individual.alive = true;
    individual.challengeBits = 0;
    people[2].loc = {39, 11};
    people[2].challengeBits = 0;

    RandomUintGenerator generator;
    generator.initialize(true, 12345);
    const auto challenge = Challenge::fromId(Challenge::LocationSequence);
    individual.loc = {30, 5};
    challenge->recordStep(people, grid, 0, 1, generator);
    CHECK(individual.challengeBits == 0);
    CHECK_FALSE(challenge->evaluate(individual, grid).first);

    individual.loc = {5, 5}; // Within range of the first two centers.
    challenge->recordStep(people, grid, 0, 1, generator);
    CHECK(individual.challengeBits == 0b001);

    challenge->recordStep(people, grid, 0, 1, generator);
    CHECK(individual.challengeBits == 0b011);

    individual.loc = {30, 5};
    challenge->recordStep(people, grid, 0, 1, generator);
    CHECK(individual.challengeBits == 0b111);
    CHECK(people[2].challengeBits == 0);
    const auto [passed, score] = challenge->evaluate(individual, grid);
    CHECK(passed);
    CHECK(score == Catch::Approx(3.0 / std::numeric_limits<unsigned>::digits));
}

TEST_CASE("Location sequence tracks only the visits that fit the individual's bit field",
          "[Domain][Challenge][Survival]")
{
    Grid grid;
    grid.init(12, 8);
    for (int index = 0; index <= std::numeric_limits<unsigned>::digits; ++index) {
        REQUIRE(grid.addBarrierCenter({5, 5}));
    }

    People people{grid};
    people.init(1);
    auto &individual = people[1];
    individual.loc = {5, 5};
    individual.alive = true;
    individual.challengeBits = 0;

    RandomUintGenerator generator;
    generator.initialize(true, 12345);
    const auto challenge = Challenge::fromId(Challenge::LocationSequence);
    for (int step = 0; step <= std::numeric_limits<unsigned>::digits; ++step) {
        challenge->recordStep(people, grid, 0, 1, generator);
    }
    CHECK(individual.challengeBits == std::numeric_limits<unsigned>::max());
    CHECK(challenge->evaluate(individual, grid) == std::make_pair(true, 1.0f));
}

} // namespace BS
