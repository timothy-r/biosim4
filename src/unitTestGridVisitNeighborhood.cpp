// unitTestGridVisitNeighborhood

#include <iostream>
#include "common/include/grid.h"

namespace BS {

void unitTestGridVisitNeighborhood(const Grid &grid)
{
    // prints each coord:
    auto printLoc = [&](Coord loc){ std::cout << loc.x << ", " << loc.y << std::endl; };

    std::cout << "Test loc 10,10 radius 1" << std::endl;
    grid.visitNeighborhood(Coord { 10, 10 }, 1.0, printLoc);

    std::cout << "\nTest loc 0,0 radius 1" << std::endl;
    grid.visitNeighborhood(Coord { 0, 0 }, 1.0, printLoc);

    std::cout << "\nTest loc 10,10 radius 1.4" << std::endl;
    grid.visitNeighborhood(Coord { 10, 10 }, 1.4, printLoc);

    std::cout << "\nTest loc 10,10 radius 1.5" << std::endl;
    grid.visitNeighborhood(Coord { 10, 10 }, 1.5, printLoc);

    std::cout << "\nTest loc 1,1 radius 1.4" << std::endl;
    grid.visitNeighborhood(Coord { 1, 1 }, 1.4, printLoc);

    std::cout << "\nTest loc 10,10 radius 2.0" << std::endl;
    grid.visitNeighborhood(Coord { 10, 10 }, 2.0, printLoc);

    std::cout << "\nTest loc sizeX-1, sizeY-1 radius 2.0" << std::endl;
    grid.visitNeighborhood(Coord { (int16_t)(grid.sizeX()-1), (int16_t)(grid.sizeY()-1) }, 2.0, printLoc);
}

} // end namespace BS
