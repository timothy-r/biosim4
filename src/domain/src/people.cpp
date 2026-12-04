// people.cpp
// Manages a container of individual agents of type Individual and their
// locations in the grid container

#include "../include/people.h"
#include "../../common/include/grid.h"
#include "../../common/include/random.h"

#include <algorithm>
#include <cassert>
#include <utility>

namespace BS {


People::People(Grid &grid) : grid{grid}
{
}


void People::init(unsigned population)
{
    // Index 0 is reserved, so add one:
    individuals.resize(population + 1);
}


unsigned People::populationSize() const
{
    return individuals.empty() ? 0 : static_cast<unsigned>(individuals.size() - 1);
}


// Safe to call during multithread mode.
// Individual will remain alive and in-world until end of sim step when
// drainDeathQueue() is called. It's ok if the same agent gets
// queued for death multiple times. It does not make sense to
// call this function for agents already dead.
void People::queueForDeath(const Individual &indiv)
{
    assert(indiv.alive);

    #pragma omp critical
    {
        deathQueue.push_back(indiv.index);
    }
}


// Called in single-thread mode at end of sim step. This executes all the
// queued deaths, removing the dead agents from the grid.
void People::drainDeathQueue()
{
    for (uint16_t index : deathQueue) {
        auto & indiv = individuals[index];
        grid.set(indiv.loc, 0);
        indiv.alive = false;
    }
    deathQueue.clear();
}


bool People::canMoveTo(Coord destination) const
{
    return grid.isInBounds(destination) && grid.isEmptyAt(destination);
}


// Safe to call during multithread mode. Individual won't move until end
// of sim step when drainMoveQueue() is called. Should only be called
// for living agents. It's ok if multiple agents are queued to move
// to the same location; only the first one will actually get moved.
void People::queueForMove(const Individual &indiv, Coord newLoc)
{
    assert(indiv.alive);

    #pragma omp critical
    {
        auto record = std::make_pair<uint16_t, Coord>(uint16_t(indiv.index), Coord(newLoc));
        moveQueue.push_back(record);
    }
}


// Called in single-thread mode at end of sim step. This executes all the
// queued movements. Each movement is typically one 8-neighbor cell distance
// but this function can move an individual any arbitrary distance. It is
// possible that an agent queued for movement was recently killed when the
// death queue was drained, so we'll ignore already-dead agents.
void People::drainMoveQueue()
{
    for (const auto &[index, destination] : moveQueue) {
        auto &individual = individuals[index];
        if (!individual.alive || !canMoveTo(destination) || grid.at(individual.loc) != index) {
            continue;
        }

        const Dir heading = (destination - individual.loc).asDir();
        grid.set(individual.loc, Grid::EMPTY);
        grid.set(destination, index);
        individual.loc = destination;
        individual.lastMoveDir = heading;
    }
    moveQueue.clear();
}

unsigned People::deathQueueSize() const
{
    return deathQueue.size();
}


float People::geneticDiversity(GenomeComparisonMethod method, RandomUintGenerator &generator) const
{
    const auto population = populationSize();
    if (population < 2) {
        return 0.0f;
    }

    const unsigned sampleCount = std::min(1000U, population);
    float similaritySum = 0.0f;

    for (unsigned sample = 0; sample < sampleCount; ++sample) {
        const unsigned first = generator(1, population - 1);
        similaritySum += individuals[first].genome->similarity(individuals[first + 1].genome, method);
    }

    return 1.0f - similaritySum / sampleCount;
}


float People::averageGenomeLength(RandomUintGenerator &generator) const
{
    const auto population = populationSize();
    if (population == 0) {
        return 0.0f;
    }

    constexpr unsigned sampleCount = 100;
    unsigned long long sum = 0;
    for (unsigned sample = 0; sample < sampleCount; ++sample) {
        sum += individuals[generator(1, population)].genome->size();
    }
    return static_cast<float>(sum) / sampleCount;
}


Individual *People::findIndividual(Coord loc)
{
    return const_cast<Individual *>(std::as_const(*this).findIndividual(loc));
}


const Individual *People::findIndividual(Coord loc) const
{
    const auto index = grid.at(loc);
    if (index == Grid::EMPTY || index == Grid::BARRIER || index >= individuals.size()) {
        return nullptr;
    }

    const Individual &individual = individuals[index];
    return individual.alive && individual.loc == loc ? &individual : nullptr;
}


Individual &People::operator[](uint16_t index)
{
    return individuals[index];
}


const Individual &People::operator[](uint16_t index) const
{
    return individuals[index];
}

} // end namespace BS
