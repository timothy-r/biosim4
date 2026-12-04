#include "../include/grid.h"
#include "../include/dir.h"
#include "../include/compass.h"
#include "../include/coord.h"
// #include "../include/polar.h"

// #include "../../createGridBarrierVisitor.h"

#include <catch2/catch_test_macros.hpp>

namespace BS {

    TEST_CASE("Grid visits exactly the cells inside a circular neighborhood", "[Grid]")
    {
        Grid grid;
        grid.init(0, 7, 5);
        std::vector<Coord> visited;
        const auto record = [&visited](Coord cell) { visited.push_back(cell); };

        SECTION("Radius one includes the center and four orthogonal neighbors")
        {
            grid.visitNeighborhood(Coord{3, 2}, 1.0f, record);
            const std::vector<Coord> expected{{2, 2}, {3, 1}, {3, 2}, {3, 3}, {4, 2}};
            CHECK(visited == expected);
        }
        SECTION("Radius 1.4 excludes diagonals")
        {
            grid.visitNeighborhood(Coord{3, 2}, 1.4f, record);
            const std::vector<Coord> expected{{2, 2}, {3, 1}, {3, 2}, {3, 3}, {4, 2}};
            CHECK(visited == expected);
        }
        SECTION("Radius one and a half also includes diagonals")
        {
            grid.visitNeighborhood(Coord{3, 2}, 1.5f, record);
            const std::vector<Coord> expected{
                {2, 1}, {2, 2}, {2, 3}, {3, 1}, {3, 2}, {3, 3}, {4, 1}, {4, 2}, {4, 3},
            };
            CHECK(visited == expected);
        }
        SECTION("Radius two includes cells exactly two steps away")
        {
            grid.visitNeighborhood(Coord{3, 2}, 2.0f, record);
            const std::vector<Coord> expected{
                {1, 2}, {2, 1}, {2, 2}, {2, 3}, {3, 0}, {3, 1}, {3, 2},
                {3, 3}, {3, 4}, {4, 1}, {4, 2}, {4, 3}, {5, 2},
            };
            CHECK(visited == expected);
        }
        SECTION("The top-right corner clips both axes")
        {
            grid.visitNeighborhood(Coord{6, 4}, 1.5f, record);
            const std::vector<Coord> expected{{5, 3}, {5, 4}, {6, 3}, {6, 4}};
            CHECK(visited == expected);
        }
        SECTION("The origin clips cells with negative coordinates")
        {
            grid.visitNeighborhood(Coord{0, 0}, 1.0f, record);
            const std::vector<Coord> expected{{0, 0}, {0, 1}, {1, 0}};
            CHECK(visited == expected);
        }
    }

    TEST_CASE("TestGridSizes","[Grid]") {
        
        Grid g = Grid();
        uint16_t numLayers = 1;
        uint16_t sizeX = 128;
        uint16_t sizeY = 128;
        g.init(numLayers, sizeX, sizeY);

        CHECK(sizeX == g.sizeX());
        CHECK(sizeY == g.sizeY());

    }

TEST_CASE("TestDefaultGridIsEmpty","[Grid]") {
    
    Grid g = Grid();

    CHECK(0 == g.sizeX());
    CHECK(0 == g.sizeY());

}

TEST_CASE("TestGridIsInBounds","[Grid]") {
    
    Grid g = Grid();
    uint16_t numLayers = 1;
    uint16_t sizeX = 128;
    uint16_t sizeY = 128;
    g.init(numLayers, sizeX, sizeY);

        Coord c1 = Coord(0, 0);

        CHECK(g.isInBounds(c1));

        Coord c2 = Coord(sizeX, sizeY);

        CHECK_FALSE(g.isInBounds(c2));

        Coord c3 = Coord(sizeX, 0);

        CHECK_FALSE(g.isInBounds(c3));

        Coord c4 = Coord(0, sizeY);

        CHECK_FALSE(g.isInBounds(c4));

        Coord c5 = Coord(sizeX/2, sizeY/2);

        CHECK(g.isInBounds(c5));
    }

    TEST_CASE("TestGridIsEmptyAt","[Grid]") {
        Grid g = Grid();
        uint16_t numLayers = 1;
        uint16_t sizeX = 128;
        uint16_t sizeY = 128;
        g.init(numLayers, sizeX, sizeY);

        Coord c1 = Coord(0, 0);
        CHECK(g.isEmptyAt(c1));

        Coord c2 = Coord(10, 10);
        g.set(c2, Grid::BARRIER);
        CHECK_FALSE(g.isEmptyAt(c2));

        Coord c3 = Coord(100, 100);
        g.set(c3, 50);
        CHECK_FALSE(g.isEmptyAt(c3));
    }

    TEST_CASE("TestGridIsBarrierAt","[Grid]") {
        Grid g = Grid();
        uint16_t numLayers = 1;
        uint16_t sizeX = 128;
        uint16_t sizeY = 128;
        g.init(numLayers, sizeX, sizeY);

        Coord c1 = Coord(30, 70);
        CHECK_FALSE(g.isBarrierAt(c1));

        Coord c2 = Coord(10, 10);
        g.set(c2, Grid::BARRIER);
        CHECK(g.isBarrierAt(c2));
    }

    TEST_CASE("TestGridIsOccupiedAt","[Grid]") {
        Grid g = Grid();
        uint16_t numLayers = 1;
        uint16_t sizeX = 128;
        uint16_t sizeY = 128;
        g.init(numLayers, sizeX, sizeY);

        Coord c1 = Coord(100, 80);
        CHECK_FALSE(g.isOccupiedAt(c1));

        Coord c2 = Coord(10, 10);
        g.set(c2, 55);
        CHECK(g.isOccupiedAt(c2));

        Coord c3 = Coord(10, 10);
        g.set(c3, Grid::BARRIER);
        CHECK_FALSE(g.isOccupiedAt(c3));
    }

    TEST_CASE("TestGridIsBorder","[Grid]") {
        Grid g = Grid();
        uint16_t numLayers = 1;
        uint16_t sizeX = 128;
        uint16_t sizeY = 128;
        g.init(numLayers, sizeX, sizeY);
        g.init(numLayers, sizeX, sizeY);

        Coord c1 = Coord(0, 0);
        CHECK(g.isBorder(c1));

        Coord c2 = Coord(10, 10);
        CHECK_FALSE(g.isBorder(c2));

        Coord c3 = Coord(sizeX-1, 10);
        CHECK(g.isBorder(c3));
    }

    TEST_CASE("TestSetBarrier","[Grid]") {

        Grid g = Grid();
        uint16_t numLayers = 1;
        uint16_t sizeX = 128;
        uint16_t sizeY = 128;
        g.init(numLayers, sizeX, sizeY);

        Coord c1 = Coord(10, 10);

        CHECK_FALSE(g.isBarrierAt(c1));

        CHECK(g.setBarrier(c1));
        g.setBarrier(c1);

        CHECK(g.isBarrierAt(c1));

    }

    TEST_CASE("TestSetBarrierFailsWhenOutOfBounds","[Grid]") {

        Grid g = Grid();
        uint16_t numLayers = 1;
        uint16_t sizeX = 128;
        uint16_t sizeY = 128;
        g.init(numLayers, sizeX, sizeY);

        Coord c1 = Coord(200, 200);

        CHECK_FALSE(g.setBarrier(c1));

        CHECK_FALSE(g.isBarrierAt(c1));

    }

    TEST_CASE("TestZeroFillClearsBarriers","[Grid]") {

        Grid g = Grid();
        uint16_t numLayers = 1;
        uint16_t sizeX = 128;
        uint16_t sizeY = 128;
        g.init(numLayers, sizeX, sizeY);

        Coord c1 = Coord(10, 10);
        g.setBarrier(c1);
        CHECK(g.isBarrierAt(c1));
        CHECK_FALSE(g.getBarrierLocations().empty());
        CHECK(g.getBarrierLocations().size() == 1);

        g.zeroFill();

        CHECK_FALSE(g.isBarrierAt(c1));
        // test barrier locations are empty
        CHECK(g.getBarrierLocations().empty());
    }

    TEST_CASE("TestGetBarrierLocations","[Grid]") {

        Grid g = Grid();
        uint16_t numLayers = 1;
        uint16_t sizeX = 128;
        uint16_t sizeY = 128;
        g.init(numLayers, sizeX, sizeY);

        CHECK(g.getBarrierLocations().empty());

        g.setBarrier({10,20});

        CHECK(g.getBarrierLocations().size() == 1);
    }

    TEST_CASE("TestLongProbeBarrierFwd","[Grid]") {

        Grid g = Grid();
        uint16_t numLayers = 1;
        uint16_t sizeX = 128;
        uint16_t sizeY = 128;
        g.init(numLayers, sizeX, sizeY);

        std::vector<Dir> directions = {Compass::N, Compass::NE, Compass::NW, Compass::W,
        Compass::SW, Compass::S, Compass::SE, Compass::E};

        SECTION("With no barriers") {
            
            Coord loc = {0,0};

            unsigned longProbeDist = 200;
            
            for (Dir dir : directions){
                unsigned result = g.longProbeBarrierFwd(loc, dir, longProbeDist);
                CHECK(result == longProbeDist);
            }
        }
    }
        // SECTION("With vertical barrier") {
        //     Coord loc = {64,64};
        //     unsigned longProbeDist = 10;

    TEST_CASE("TestGetLayerMagnitudeWithZeroLayers","[Grid]") {

        Grid g = Grid();
        uint16_t numLayers = 0;
        uint16_t sizeX = 128;
        uint16_t sizeY = 128;
        g.init(numLayers, sizeX, sizeY);

        Coord c1 = Coord(10, 10);
        uint8_t mag = g.getLayerMagnitude(1, c1);
        CHECK(0 == mag);
    }

    TEST_CASE("TestGetLayerMagnitude","[Grid]") {

        Grid g = Grid();
        uint16_t numLayers = 1;
        uint16_t sizeX = 128;
        uint16_t sizeY = 128;
        g.init(numLayers, sizeX, sizeY);

        Coord c1 = Coord(10, 10);
        uint8_t mag = g.getLayerMagnitude(0, c1);
        CHECK(0 == mag);
    }

    TEST_CASE("TestFadeLayerWithZeroLayers","[Grid]") {

        Grid g = Grid();
        uint16_t numLayers = 0;
        uint16_t sizeX = 128;
        uint16_t sizeY = 128;
        g.init(numLayers, sizeX, sizeY);

        g.fadeLayer(1);

        Coord c1 = Coord(10, 10);
        uint8_t mag = g.getLayerMagnitude(1, c1);
        CHECK(0 == mag);
    }

    TEST_CASE("TestFadeLayer","[Grid]") {

        Grid g = Grid();
        uint16_t numLayers = 1;
        uint16_t sizeX = 128;
        uint16_t sizeY = 128;
        g.init(numLayers, sizeX, sizeY);

        g.fadeLayer(1);

        Coord c1 = Coord(10, 10);
        uint8_t mag = g.getLayerMagnitude(0, c1);
        CHECK(0 == mag);
    }

    TEST_CASE("TestHasLayerZeroLayers","[Grid]") {

        Grid g = Grid();
        uint16_t numLayers = 0;
        uint16_t sizeX = 128;
        uint16_t sizeY = 128;
        g.init(numLayers, sizeX, sizeY);

        CHECK_FALSE(g.hasLayer(0));
        CHECK_FALSE(g.hasLayer(1));
        
        CHECK_FALSE(g.hasLayer(10));
    }

    TEST_CASE("TestHasLayer","[Grid]") {

        Grid g = Grid();
        uint16_t numLayers = 1;
        uint16_t sizeX = 128;
        uint16_t sizeY = 128;
        g.init(numLayers, sizeX, sizeY);

        CHECK(g.hasLayer(0));
        CHECK_FALSE(g.hasLayer(1));
        
        CHECK_FALSE(g.hasLayer(10));
    }

    TEST_CASE("A long barrier probe skips occupied cells", "[Grid][GridProbe]")
    {
        Grid grid;
        grid.init(0, 8, 4);
        REQUIRE(grid.set({2, 1}, 1));
        REQUIRE(grid.setBarrier({4, 1}));

        CHECK(grid.longProbeBarrierFwd({1, 1}, Dir{Compass::E}, 6) == 2);
        CHECK(grid.longProbeBarrierFwd({3, 1}, Dir{Compass::E}, 6) == 0);
        CHECK(grid.longProbeBarrierFwd({1, 1}, Dir{Compass::E}, 2) == 2);
    }

    TEST_CASE("Population probes stop at the first agent", "[Grid][GridProbe]")
    {
        Grid grid;
        grid.init(0, 8, 4);
        REQUIRE(grid.set({4, 1}, 1));
        REQUIRE(grid.set({6, 1}, 2));

        CHECK(grid.longProbePopulationFwd({1, 1}, Dir{Compass::E}, 6) == 2);
        CHECK(grid.longProbePopulationFwd({3, 1}, Dir{Compass::E}, 6) == 0);
    }

    TEST_CASE("Population probes return full range when blocked or facing out of bounds", "[Grid][GridProbe]")
    {
        Grid grid;
        grid.init(0, 8, 4);
        REQUIRE(grid.setBarrier({3, 1}));
        REQUIRE(grid.set({4, 1}, 1));

        CHECK(grid.longProbePopulationFwd({1, 1}, Dir{Compass::E}, 6) == 6);
        CHECK(grid.longProbePopulationFwd({0, 1}, Dir{Compass::W}, 6) == 6);
        CHECK(grid.longProbeBarrierFwd({0, 1}, Dir{Compass::W}, 6) == 6);
    }

    TEST_CASE("Grid counts available cells and occupants independently of barriers", "[Grid][GridQueries]")
    {
        Grid grid;
        grid.init(0, 4, 3);
        REQUIRE(grid.set({0, 0}, 1));
        REQUIRE(grid.setBarrier({1, 1}));
        REQUIRE(grid.set({2, 0}, 2));

        CHECK(grid.countEmptyCells() == 9);
        const auto corner = grid.countNeighborhood({0, 0}, 1.5f);
        CHECK(corner.cells == 4);
        CHECK(corner.occupied == 1);
    }

    TEST_CASE("Grid finds the closest corner and the closest registered barrier center", "[Grid][GridQueries]")
    {
        Grid grid;
        grid.init(0, 12, 8);
        CHECK(grid.distanceToNearestCorner({10, 5}) == 2);
        CHECK(grid.distanceToNearestCorner({0, 7}) == 0);
        CHECK_FALSE(grid.distanceToNearestBarrierCenter({5, 2}).has_value());

        REQUIRE(grid.addBarrierCenter({0, 0}));
        REQUIRE(grid.addBarrierCenter({8, 2}));
        REQUIRE(grid.addBarrierCenter({5, 4}));
        CHECK(grid.distanceToNearestBarrierCenter({5, 2}) == 2U);
    }

    TEST_CASE("Reinitializing a Grid clears occupants, signals, and barrier metadata", "[Grid]")
    {
        Grid grid;
        grid.init(2, 8, 4);
        REQUIRE(grid.setBarrier({7, 3}));
        REQUIRE(grid.addBarrierCenter({7, 3}));
        REQUIRE(grid.set({0, 0}, 1));
        grid.incrementLayer(0, {0, 0});

        grid.init(1, 3, 5);

        CHECK(grid.sizeX() == 3);
        CHECK(grid.sizeY() == 5);
        CHECK(grid.isEmptyAt({0, 0}));
        CHECK(grid.getLayerMagnitude(0, {0, 0}) == 0);
        CHECK_FALSE(grid.hasLayer(1));
        CHECK(grid.getBarrierLocations().empty());
        CHECK(grid.getBarrierCenters().empty());
    }

} // namespace BS
