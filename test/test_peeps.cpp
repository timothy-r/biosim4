#include "../src/peeps.h"

#include <catch2/catch_test_macros.hpp>

namespace BS {

// Peeps uses these simulator-owned objects. The test binary supplies its own.
Grid grid;
Peeps peeps;

TEST_CASE("Draining the move queue keeps grid occupancy and individuals in sync", "[Peeps]")
{
    grid = Grid{};
    grid.init(0, 5, 4);
    peeps = Peeps{};
    peeps.init(2);

    const Coord firstStart{1, 1};
    const Coord secondStart{3, 1};
    const Coord destination{2, 1};

    Individual &first = peeps[1];
    first.index = 1;
    first.loc = firstStart;
    first.alive = true;
    grid.set(firstStart, first.index);

    Individual &second = peeps[2];
    second.index = 2;
    second.loc = secondStart;
    second.alive = true;
    grid.set(secondStart, second.index);

    peeps.queueForMove(first, destination);
    CHECK(first.loc == firstStart);
    CHECK(grid.isEmptyAt(destination));

    SECTION("An accepted move updates the individual and both cells")
    {
        peeps.drainMoveQueue();

        CHECK(grid.isEmptyAt(firstStart));
        REQUIRE(grid.at(destination) == first.index);
        CHECK(first.loc == destination);
        CHECK(first.lastMoveDir == Compass::E);
        CHECK(&peeps.getIndiv(destination) == &first);
    }

    SECTION("The first queued move wins when two individuals target the same cell")
    {
        peeps.queueForMove(second, destination);
        peeps.drainMoveQueue();

        CHECK(grid.isEmptyAt(firstStart));
        REQUIRE(grid.at(destination) == first.index);
        CHECK(first.loc == destination);
        CHECK(&peeps.getIndiv(destination) == &first);
        REQUIRE(grid.at(secondStart) == second.index);
        CHECK(second.loc == secondStart);
        CHECK(&peeps.getIndiv(secondStart) == &second);
    }
}

} // namespace BS
