#include "../src/simulator.h"

#include <catch2/catch_test_macros.hpp>

namespace BS {

namespace {
constexpr uint16_t width = 5;
constexpr uint16_t height = 3;

const Params testParams = [] {
    Params params{};
    params.sizeX = width;
    params.sizeY = height;
    return params;
}();
} // namespace

// Signals currently uses the simulator globals. The unit test supplies those inputs.
Grid grid;
Signals signals;
const Params &p = testParams;

TEST_CASE("Signals spread, saturate, and decay on their own layer", "[Signals]")
{
    grid.init(0, width, height);
    signals.init(2, width, height);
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

} // namespace BS
