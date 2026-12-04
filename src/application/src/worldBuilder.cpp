#include "../include/worldBuilder.h"
#include "../../common/include/gridBuilder.h"
#include "../../domain/include/individualBuilder.h"
#include "../../domain/include/people.h"
#include "../../domain/include/signals.h"

#include <cstdint>
#include <stdexcept>
#include <string>

namespace BS {

WorldBuilder::WorldBuilder(Grid &grid, Signals &signals, People &people)
    : grid{grid}, signals{signals}, people{people}
{
}

void WorldBuilder::buildPopulation(const Settings &settings, RandomUintGenerator &generator,
                                   const std::vector<std::shared_ptr<Genome>> &parentGenomes)
{
    GridBuilder gridBuilder(generator);
    gridBuilder.createBarrier(grid, GridBuilder::barrierType(settings.barrierType));

    const auto population = people.populationSize();
    const auto availableCells = grid.countEmptyCells();
    if (population > availableCells) {
        throw std::invalid_argument("Population " + std::to_string(population)
                                    + " exceeds the " + std::to_string(availableCells)
                                    + " available cells after placing barriers.");
    }
    signals.zeroFill();

    GenomeBuilder genomeBuilder(
        generator, settings.genomeInitialLengthMin, settings.genomeInitialLengthMax, settings.genomeMaxLength,
        settings.pointMutationRate, settings.geneInsertionDeletionRate, settings.deletionRatio,
        settings.sexualReproduction, settings.chooseParentsByFitness
    );
    IndividualBuilder individualBuilder(generator, grid, genomeBuilder,
                                        settings.longProbeDistance, settings.maxNumberNeurons);

    for (unsigned index = 1; index <= population; ++index) {
        const auto individualIndex = static_cast<uint16_t>(index);
        if (parentGenomes.empty()) {
            individualBuilder.initIndividual(people[individualIndex], individualIndex);
        } else {
            individualBuilder.reinitIndividual(people[individualIndex], individualIndex, parentGenomes);
        }
    }
}

} // namespace BS
