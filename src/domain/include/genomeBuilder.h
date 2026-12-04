#pragma once

#include <memory>
#include "./genome.h"
#include "genomeMutator.h"
#include "../../common/include/random.h"

namespace BS
{
    class GenomeBuilder {

        public:
            GenomeBuilder(RandomUintGenerator &r, unsigned min, unsigned max, unsigned gml, double pmr, double gidr, double dr, bool sr, bool cp);

            std::shared_ptr<Genome> makeRandomGenome();
            
            std::shared_ptr<Genome> generateChildGenome(const std::vector<std::shared_ptr<Genome>> &parentGenomes);

        private:
            RandomUintGenerator& randomUint;
            unsigned minLength;
            unsigned maxLength;
            GenomeMutator mutator;
            bool sexualReproduction;
            bool chooseParentsByFitness;
            
            void cropLength(std::shared_ptr<Genome> genome, unsigned length);

    };


} // namespace BS
