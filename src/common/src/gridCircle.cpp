#include "../include/gridCircle.h"

namespace BS
{
    GridCircle::GridCircle(Grid &g, Coord l, float r) : grid(g), loc(l), radius(r) {}

    // GridCircle::~GridCircle() {}

    void GridCircle::accept(GridLocationVisitor &visitor)
    {
        grid.visitNeighborhood(loc, radius, [&visitor](Coord cell) { visitor.visit(cell); });
    } 

} // namespace BS

