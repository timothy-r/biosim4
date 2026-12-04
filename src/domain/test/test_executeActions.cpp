#include "../include/executeActions.h"
#include "../include/people.h"
#include "../include/signals.h"
#include "../../common/include/dirFactory.h"
#include "../../common/include/grid.h"
#include "../../common/include/random.h"

#include <array>
#include <memory>

#include <catch2/catch_test_macros.hpp>

namespace BS {

namespace {

struct ActionWorld {
    Grid grid;
    Signals signals{grid};
    People people{grid};
    RandomUintGenerator generator;
    const Coord start{2, 2};
    std::array<float, Action::NUM_ACTIONS> actionLevels{};

    ActionWorld()
    {
        grid.init(1, 6, 5);
        signals.init(1);
        people.init(1);
        generator.initialize(true, 12345);

        Individual &individual = people[1];
        individual.initialize(1, start, std::make_shared<Genome>(), Dir{Compass::N}, 7, 4);
        REQUIRE(grid.set(start, individual.index));
    }

    void execute(unsigned curveK = 2)
    {
        executeActions(people[1], actionLevels, grid, people, signals, generator, curveK, false);
    }
};

} // namespace

TEST_CASE_METHOD(ActionWorld, "executeActions emits signals immediately and defers legal moves", "[ExecuteActions]")
{
    const Coord destination{3, 2};
    const Coord beyondDestination{4, 2};
    Individual &individual = people[1];

    // Saturate the requested actions with a fixed seed for the probability checks.
    actionLevels[Action::SET_RESPONSIVENESS] = 20.0f;
    actionLevels[Action::SET_OSCILLATOR_PERIOD] = -1.0f;
    actionLevels[Action::SET_LONGPROBE_DIST] = 1.0f;
    actionLevels[Action::EMIT_SIGNAL0] = 20.0f;
    actionLevels[Action::MOVE_X] = 20.0f;

    const auto executeAndCheckImmediateEffects = [&] {
        execute();

        CHECK(individual.responsiveness == 1.0f);
        CHECK(individual.oscPeriod == 4);
        CHECK(individual.longProbeDist == 29);
        CHECK(individual.loc == start);
        CHECK(grid.at(start) == individual.index);
        CHECK(signals.getMagnitude(0, start) == 3);
        CHECK(signals.getMagnitude(0, destination) == 1);
        CHECK(signals.getMagnitude(0, beyondDestination) == 0);
    };

    SECTION("An empty destination receives the individual when the queue drains")
    {
        executeAndCheckImmediateEffects();
        CHECK(grid.isEmptyAt(destination));

        people.drainMoveQueue();

        CHECK(individual.loc == destination);
        CHECK(individual.lastMoveDir == Compass::E);
        CHECK(grid.isEmptyAt(start));
        CHECK(grid.at(destination) == individual.index);
    }

    SECTION("A blocked destination never enters the queue")
    {
        REQUIRE(grid.setBarrier(destination));
        executeAndCheckImmediateEffects();

        CHECK(grid.isBarrierAt(destination));
        // Clear the barrier before draining to distinguish rejection from a queued move.
        REQUIRE(grid.set(destination, Grid::EMPTY));
        people.drainMoveQueue();

        CHECK(individual.loc == start);
        CHECK(individual.lastMoveDir == Compass::N);
        CHECK(grid.at(start) == individual.index);
        CHECK(grid.isEmptyAt(destination));
    }
}

TEST_CASE_METHOD(ActionWorld, "Responsiveness gates emission and opposing moves cancel", "[ExecuteActions]")
{
    actionLevels[Action::SET_RESPONSIVENESS] = 1.1f;
    actionLevels[Action::EMIT_SIGNAL0] = 20.0f;
    actionLevels[Action::MOVE_EAST] = 20.0f;
    actionLevels[Action::MOVE_WEST] = 20.0f;

    SECTION("The shallower response curve allows signal emission with this seed")
    {
        execute(1);

        CHECK(signals.getMagnitude(0, start) == 3);
    }

    SECTION("The steeper response curve puts the signal below the emission threshold")
    {
        execute(4);

        CHECK(signals.getMagnitude(0, start) == 0);
    }

    people.drainMoveQueue();
    CHECK(people[1].loc == start);
    CHECK(people[1].lastMoveDir == Compass::N);
    CHECK(grid.at(start) == people[1].index);
    CHECK(grid.isEmptyAt(Coord{1, 2}));
    CHECK(grid.isEmptyAt(Coord{3, 2}));
}

TEST_CASE_METHOD(ActionWorld, "Relative and seeded random actions produce the expected move", "[ExecuteActions]")
{
    actionLevels[Action::SET_RESPONSIVENESS] = 20.0f;
    Coord destination;
    Dir expectedDirection;

    SECTION("Forward and left combine relative to the current heading")
    {
        actionLevels[Action::MOVE_FORWARD] = 20.0f;
        actionLevels[Action::MOVE_LEFT] = 20.0f;
        destination = Coord{1, 3};
        expectedDirection = Compass::NW;

        execute();
    }

    SECTION("Random movement consumes the supplied generator in action order")
    {
        actionLevels[Action::MOVE_RANDOM] = 20.0f;
        auto expectedGenerator = generator;
        expectedDirection = DirFactory::random8(expectedGenerator);
        destination = start + expectedDirection;
        expectedGenerator(); // X-axis movement probability
        expectedGenerator(); // Y-axis movement probability

        execute();

        CHECK(generator() == expectedGenerator());
    }

    CHECK(people[1].loc == start);
    REQUIRE(grid.isEmptyAt(destination));
    people.drainMoveQueue();
    CHECK(people[1].loc == destination);
    CHECK(people[1].lastMoveDir == expectedDirection);
    CHECK(grid.isEmptyAt(start));
    CHECK(grid.at(destination) == people[1].index);
}

} // namespace BS
