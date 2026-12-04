#include "../include/individualSensorContext.h"
#include "../../common/include/grid.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

namespace BS {
namespace {

class SensorFixture {
public:
    SensorFixture() { grid.init(0, 7, 5); }

    Grid grid;
    const Coord center{3, 2};
    IndividualSensorContext context{
        grid, 10, 2.0f, 1.0f, 4, 100,
        [](unsigned, Coord) { return 0U; }, {}, {}, {},
    };
};

} // namespace

TEST_CASE_METHOD(SensorFixture, "Population density ignores the observer, barriers, and perpendicular neighbors",
                 "[IndividualSensorContext]")
{
    REQUIRE(grid.set(center, 1));
    REQUIRE(grid.set({3, 3}, 2));
    REQUIRE(grid.setBarrier({4, 2}));

    CHECK(context.getPopulationDensityAlongAxis(center, Dir{Compass::E}) == 0.5f);
    CHECK(context.getPopulationDensityAlongAxis(center, Dir{Compass::N}) == Catch::Approx(13.0 / 24.0));
}

TEST_CASE_METHOD(SensorFixture, "Directional population density weights closer neighbors more strongly",
                 "[IndividualSensorContext]")
{
    REQUIRE(grid.set({4, 2}, 1));
    REQUIRE(grid.set({1, 2}, 2));

    CHECK(context.getPopulationDensityAlongAxis(center, Dir{Compass::E}) == Catch::Approx(25.0 / 48.0));
    CHECK(context.getPopulationDensityAlongAxis(center, Dir{Compass::W}) == Catch::Approx(23.0 / 48.0));
}

TEST_CASE_METHOD(SensorFixture, "Signal density averages only in-bounds cells on the requested layer",
                 "[IndividualSensorContext]")
{
    context.signalMagnitude = [](unsigned layer, Coord loc) {
        return layer == 2 && loc == Coord{0, 0} ? 100U : 0U;
    };

    CHECK(context.getSignalDensity(2, {0, 0}) == Catch::Approx(1.0 / 3.0));
    CHECK(context.getSignalDensity(0, {0, 0}) == 0.0f);
    CHECK(context.getSignalDensity(2, center) == 0.0f);
}

TEST_CASE_METHOD(SensorFixture, "Directional signal density responds to the axis and ignores the center",
                 "[IndividualSensorContext]")
{
    context.signalMagnitude = [this](unsigned layer, Coord loc) {
        return layer == 1 && (loc == center || loc == Coord{4, 2}) ? 100U : 0U;
    };

    CHECK(context.getSignalDensityAlongAxis(1, center, Dir{Compass::E}) == Catch::Approx(7.0 / 12.0));
    CHECK(context.getSignalDensityAlongAxis(1, center, Dir{Compass::W}) == Catch::Approx(5.0 / 12.0));
    CHECK(context.getSignalDensityAlongAxis(1, center, Dir{Compass::N}) == 0.5f);
    CHECK(context.getSignalDensityAlongAxis(0, center, Dir{Compass::E}) == 0.5f);
}

} // namespace BS
