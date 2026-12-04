#include "../include/signals.h"
#include "../../common/include/grid.h"

#include <catch2/catch_test_macros.hpp>

namespace BS {

TEST_CASE("Signals spread, saturate, and decay on their own layer", "[Signals]")
{
    constexpr uint16_t width = 5;
    constexpr uint16_t height = 3;
    Grid grid;
    grid.init(width, height);
    Signals signals{grid};
    signals.init(2);
    const Coord corner{0, 0};
    const Coord neighbor{1, 0};
    const Coord distant{2, 0};

    SECTION("A corner emission increases the center and all in-bounds neighbors")
    {
        signals.increment(0, corner);

        for (int16_t x = 0; x < width; ++x) {
            for (int16_t y = 0; y < height; ++y) {
                const Coord loc{x, y};
                const unsigned expected = loc == corner ? 3 : (x <= 1 && y <= 1 ? 1 : 0);
                CHECK(signals.getMagnitude(0, loc) == expected);
                CHECK(signals.getMagnitude(1, loc) == 0);
            }
        }
    }

    SECTION("Emission saturates without wrapping")
    {
        signals[0][corner.x][corner.y] = SIGNAL_MAX - 1;
        signals[0][neighbor.x][neighbor.y] = SIGNAL_MAX;

        signals.increment(0, corner);

        CHECK(signals.getMagnitude(0, corner) == SIGNAL_MAX);
        CHECK(signals.getMagnitude(0, neighbor) == SIGNAL_MAX);
        CHECK(signals.getMagnitude(0, distant) == 0);
    }

    SECTION("Fading stops at zero and leaves the other layer alone")
    {
        signals.increment(0, corner);
        signals.increment(1, corner);

        signals.fade(0);
        CHECK(signals.getMagnitude(0, corner) == 2);
        CHECK(signals.getMagnitude(0, neighbor) == 0);
        CHECK(signals.getMagnitude(0, distant) == 0);
        CHECK(signals.getMagnitude(1, corner) == 3);

        signals.fade(0);
        signals.fade(0);
        signals.fade(0);
        CHECK(signals.getMagnitude(0, corner) == 0);
        CHECK(signals.getMagnitude(0, neighbor) == 0);
        CHECK(signals.getMagnitude(1, corner) == 3);
    }
}

TEST_CASE("Each Signals instance uses its own grid and layers", "[Signals]")
{
    Grid firstGrid;
    firstGrid.init(5, 3);
    Signals first{firstGrid};
    first.init(1);

    Grid secondGrid;
    secondGrid.init(3, 5);
    Signals second{secondGrid};
    second.init(1);

    const Coord sharedCell{2, 2};
    const Coord firstSource{3, 2};
    const Coord secondSource{2, 3};

    first.increment(0, firstSource);
    CHECK(first.getMagnitude(0, firstSource) == 3);
    CHECK(first.getMagnitude(0, sharedCell) == 1);
    CHECK(second.getMagnitude(0, sharedCell) == 0);
    CHECK(second.getMagnitude(0, secondSource) == 0);

    second.increment(0, secondSource);
    first.fade(0);
    CHECK(first.getMagnitude(0, firstSource) == 2);
    CHECK(first.getMagnitude(0, sharedCell) == 0);
    CHECK(second.getMagnitude(0, secondSource) == 3);
    CHECK(second.getMagnitude(0, sharedCell) == 1);

    second.zeroFill();
    CHECK(second.getMagnitude(0, secondSource) == 0);
    CHECK(second.getMagnitude(0, sharedCell) == 0);
    CHECK(first.getMagnitude(0, firstSource) == 2);
}

TEST_CASE("Clearing occupancy and resetting signal layers are independent operations", "[Signals][SignalStorage]")
{
    Grid grid;
    grid.init(5, 3);
    Signals signals{grid};
    signals.init(2);
    const Coord cell{2, 1};

    REQUIRE(grid.set(cell, 1));
    signals.increment(0, cell);
    signals.increment(1, cell);
    grid.zeroFill();
    CHECK(grid.isEmptyAt(cell));
    CHECK(signals.getMagnitude(0, cell) == 3);
    CHECK(signals.getMagnitude(1, cell) == 3);

    REQUIRE(grid.set(cell, 1));
    signals.zeroFill();
    CHECK(grid.at(cell) == 1);
    CHECK(signals.getMagnitude(0, cell) == 0);
    CHECK(signals.getMagnitude(1, cell) == 0);
}

TEST_CASE("Reinitializing Signals fits the current grid and clears the previous magnitudes",
          "[Signals][SignalStorage]")
{
    Grid grid;
    grid.init(5, 3);
    Signals signals{grid};
    signals.init(2);
    signals.increment(1, {2, 1});

    grid.init(3, 5);
    signals.init(2);

    REQUIRE(signals[1].size() == grid.sizeX());
    REQUIRE(signals[1][0].size() == grid.sizeY());
    CHECK(signals.getMagnitude(1, {2, 1}) == 0);
    CHECK(signals.getMagnitude(1, {2, 4}) == 0);
    signals.increment(1, {2, 4});
    CHECK(signals.getMagnitude(1, {2, 4}) == 3);
    CHECK(signals.getMagnitude(0, {2, 4}) == 0);
}

TEST_CASE("Concurrent signal emissions preserve every increment", "[Signals]")
{
    Grid grid;
    grid.init(5, 5);
    Signals signals{grid};
    signals.init(1);

    constexpr int emissions = 32;
    const Coord center{2, 2};

#pragma omp parallel for num_threads(4)
    for (int emission = 0; emission < emissions; ++emission) {
        signals.increment(0, center);
    }

    CHECK(signals.getMagnitude(0, center) == 3 * emissions);
    CHECK(signals.getMagnitude(0, Coord{3, 2}) == emissions);
    CHECK(signals.getMagnitude(0, Coord{3, 3}) == emissions);
    CHECK(signals.getMagnitude(0, Coord{4, 2}) == 0);
}

} // namespace BS
