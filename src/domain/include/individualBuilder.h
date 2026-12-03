#pragma once
#include <memory>
#include "./individual.h"
#include "./genomeBuilder.h"

#include "../../common/include/grid.h"
#include "../../dirFactory.h"

namespace BS
{
    class IndividualBuilder {

        public:

            IndividualBuilder(RandomUintGenerator &r, Grid &g, GenomeBuilder &builder,
                         unsigned dist, unsigned maxNumberNeurons);

            void initIndividual(Individual &i, uint16_t index);
            void reinitIndividual(Individual &i, uint16_t index, const std::vector<std::shared_ptr<Genome>> &parentGenomes);

        private:

            Coord findEmptyLocation() const;

            RandomUintGenerator& randomUint;
            Grid &grid;
            GenomeBuilder &genomeBuilder;
            unsigned longProbeDist;
            unsigned maxNumberNeurons;
    };

} // namespace BS
