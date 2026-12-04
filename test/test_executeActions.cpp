#include "../src/simulator.h"

#include <array>

#include <catch2/catch_test_macros.hpp>

namespace BS {

void executeActions(Individual &individual, std::array<float, Action::NUM_ACTIONS> &actionLevels);

TEST_CASE("executeActions emits signals immediately and defers legal moves", "[ExecuteActions]")
{
    grid.init(p.signalLayers, p.sizeX, p.sizeY);
    grid.zeroFill();
    signals.init(p.signalLayers);
    people.init(p.population);
    randomUint.initialize(true, 12345);

    const Coord start{2, 2};
    const Coord destination{3, 2};
    const Coord beyondDestination{4, 2};
    Individual &individual = people[1];
    individual.initialize(1, start, std::make_shared<Genome>(), Dir{Compass::N}, 7, 4);
    REQUIRE(grid.set(start, individual.index));

    // Saturate the requested actions with a fixed seed for the probability checks.
    std::array<float, Action::NUM_ACTIONS> actionLevels{};
    actionLevels[Action::SET_RESPONSIVENESS] = 20.0f;
    actionLevels[Action::SET_OSCILLATOR_PERIOD] = -1.0f;
    actionLevels[Action::SET_LONGPROBE_DIST] = 1.0f;
    actionLevels[Action::EMIT_SIGNAL0] = 20.0f;
    actionLevels[Action::MOVE_X] = 20.0f;

    const auto executeAndCheckImmediateEffects = [&] {
        executeActions(individual, actionLevels);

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

} // namespace BS
