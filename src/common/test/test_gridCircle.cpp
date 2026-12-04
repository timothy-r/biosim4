#include "../include/gridCircle.h"
#include "../include/gridShapeFactory.h"

#include <vector>

#include <catch2/catch_test_macros.hpp>

namespace BS {
namespace {

class RecordingVisitor final : public GridLocationVisitor {
public:
    void visit(Coord loc) override { cells.push_back(loc); }

    std::vector<Coord> cells;
};

} // namespace

TEST_CASE("GridCircle visits exactly the cells inside the circle on a rectangular grid", "[GridCircle]")
{
    Grid grid;
    grid.init(0, 6, 4);
    GridCircle circle(grid, {3, 2}, 1.0f);
    RecordingVisitor visitor;

    circle.accept(visitor);

    const std::vector<Coord> expected{{2, 2}, {3, 1}, {3, 2}, {3, 3}, {4, 2}};
    CHECK(visitor.cells == expected);
}

TEST_CASE("A circle from GridShapeFactory clips correctly at the origin", "[GridCircle][GridShapeFactory]")
{
    Grid grid;
    grid.init(0, 6, 4);
    const auto circle = GridShapeFactory::createGridCircle(grid, {0, 0}, 1.5f);
    RecordingVisitor visitor;

    circle->accept(visitor);

    const std::vector<Coord> expected{{0, 0}, {0, 1}, {1, 0}, {1, 1}};
    CHECK(visitor.cells == expected);
}

TEST_CASE("A rectangle from GridShapeFactory includes both endpoints and clips at the grid bounds",
          "[GridRectangle][GridShapeFactory]")
{
    Grid grid;
    grid.init(0, 4, 3);
    const auto rectangle = GridShapeFactory::createGridRectangle(grid, {-1, 1}, {2, 4});
    RecordingVisitor visitor;

    rectangle->accept(visitor);

    const std::vector<Coord> expected{{0, 1}, {0, 2}, {1, 1}, {1, 2}, {2, 1}, {2, 2}};
    CHECK(visitor.cells == expected);
}

TEST_CASE("A zero-radius GridCircle visits only its center", "[GridCircle]")
{
    Grid grid;
    grid.init(0, 6, 4);
    GridCircle circle(grid, {2, 1}, 0.0f);
    RecordingVisitor visitor;

    circle.accept(visitor);

    CHECK(visitor.cells == std::vector<Coord>{{2, 1}});
}

} // namespace BS
