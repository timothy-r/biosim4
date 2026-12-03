#ifndef PEEPS_H_INCLUDED
#define PEEPS_H_INCLUDED

#include <cstdint>
#include <vector>
#include "common/include/coord.h"
#include "common/include/grid.h"  
#include "params.h"
#include "domain/include/individual.h"

namespace BS {

struct Individual;
extern class Grid grid;

// This class keeps track of alive and dead Individual's and where they
// are in the Grid.
// Peeps allows spawning a live Individual at a random or specific location
// in the grid, moving Individual's from one grid location to another, and
// killing any Individual.
// All the Individual instances, living and dead, are stored in the private
// .individuals member. The .cull() function will remove dead members and
// replace their slots in the .individuals container with living members
// from the end of the container for compacting the container.
// Each Individual has an identifying index in the range 1..0xfffe that is
// stored in the Grid at the location where the Individual resides, such that
// a Grid element value n refers to .individuals[n]. Index value 0 is
// reserved, i.e., .individuals[0] is not a valid individual.
// This class does not manage properties inside Individual except for the
// Individual's location in the grid and its aliveness.
class Peeps {
public:
    Peeps(); // makes zero individuals
    void init(unsigned population);
    void queueForDeath(const Individual &);
    void drainDeathQueue();
    void queueForMove(const Individual &, Coord newLoc);
    void drainMoveQueue();
    unsigned deathQueueSize() const { return deathQueue.size(); }
    // getIndiv() does no error checking -- check first that loc is occupied
    Individual & getIndiv(Coord loc) { return individuals[grid.at(loc)]; }
    const Individual & getIndiv(Coord loc) const { return individuals[grid.at(loc)]; }
    // Direct access:
    Individual & operator[](uint16_t index) { return individuals[index]; }
    Individual const & operator[](uint16_t index) const { return individuals[index]; }
private:
    std::vector<Individual> individuals; // Index value 0 is reserved
    std::vector<uint16_t> deathQueue;
    std::vector<std::pair<uint16_t, Coord>> moveQueue;
};

} // end namespace BS

#endif // PEEPS_H_INCLUDED
