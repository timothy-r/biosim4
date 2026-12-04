#ifndef PEOPLE_H_INCLUDED
#define PEOPLE_H_INCLUDED

#include <cstdint>
#include <utility>
#include <vector>
#include "../../common/include/coord.h"
#include "individual.h"

namespace BS {

class Grid;
struct RandomUintGenerator;

// This class keeps track of alive and dead Individual's and where they
// are in the Grid.
// People allows spawning a live Individual at a random or specific location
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
class People {
public:
    explicit People(Grid &grid);
    void init(unsigned population);
    unsigned populationSize() const;
    void queueForDeath(const Individual &);
    void drainDeathQueue();
    bool canMoveTo(Coord destination) const;
    void queueForMove(const Individual &, Coord newLoc);
    void drainMoveQueue();
    unsigned deathQueueSize() const;

    // Samples adjacent indices from the stored population, including dead individuals.
    float geneticDiversity(GenomeComparisonMethod method, RandomUintGenerator &generator) const;
    // Estimates the mean from 100 draws with replacement, including dead individuals.
    // Returns zero for an empty population without drawing from the generator.
    float averageGenomeLength(RandomUintGenerator &generator) const;
    // Returns the living individual at this location, or nullptr if there is none.
    Individual *findIndividual(Coord loc);
    const Individual *findIndividual(Coord loc) const;
    // Direct access:
    Individual &operator[](uint16_t index);
    const Individual &operator[](uint16_t index) const;
private:
    Grid &grid;
    std::vector<Individual> individuals; // Index value 0 is reserved
    std::vector<uint16_t> deathQueue;
    std::vector<std::pair<uint16_t, Coord>> moveQueue;
};

} // end namespace BS

#endif // PEOPLE_H_INCLUDED
