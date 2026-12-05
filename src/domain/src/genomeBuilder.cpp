#include <iostream>
#include <cassert>

#include "../include/genomeBuilder.h"

namespace BS
{
    GenomeBuilder::GenomeBuilder(RandomUintGenerator &generator, unsigned minLength, unsigned maxLength,
                                 unsigned genomeMaxLength, double pointMutationRate, double insertionDeletionRate,
                                 double deletionRatio, bool sexualReproduction, bool chooseParentsByFitness)
        : randomUint{generator}, minLength{minLength}, maxLength{maxLength},
          mutator{generator, {genomeMaxLength, pointMutationRate, insertionDeletionRate, deletionRatio}},
          sexualReproduction{sexualReproduction}, chooseParentsByFitness{chooseParentsByFitness}
    {
    }

    std::shared_ptr<Genome> GenomeBuilder::makeRandomGenome()
    {
        std::shared_ptr<Genome> genome = std::make_shared<Genome>();

        unsigned length = randomUint(minLength, maxLength);
        for (unsigned n = 0; n < length; ++n) {
            genome->add(Gene::random(randomUint));
        }

        return genome;
    }

    // This generates a child genome from one or two parent genomes.
    // If the parameter p.sexualReproduction is true, two parents contribute
    // genes to the offspring. The new genome may undergo mutation.
    // Must be called in single-thread mode between generations
    std::shared_ptr<Genome> GenomeBuilder::generateChildGenome(const std::vector<std::shared_ptr<Genome>> &parentGenomes)
    {
        // random parent (or parents if sexual reproduction) with random
        // mutations
        // Genome genome;
        std::shared_ptr<Genome> genome = std::make_shared<Genome>();

        unsigned parent1Idx;
        unsigned parent2Idx;

        // Choose two parents randomly from the candidates. If the parameter
        // p.chooseParentsByFitness is false, then we choose at random from
        // all the candidate parents with equal preference. If the parameter is
        // true, then we give preference to candidate parents according to their
        // score. Their score was computed by the survival/selection algorithm
        // in the simulation.
        if (chooseParentsByFitness && parentGenomes.size() > 1) {
            parent1Idx = randomUint(1, parentGenomes.size() - 1);
            parent2Idx = randomUint(0, parent1Idx - 1);
        } else {
            parent1Idx = randomUint(0, parentGenomes.size() - 1);
            parent2Idx = randomUint(0, parentGenomes.size() - 1);
        }

        const std::shared_ptr<Genome> g1 = parentGenomes[parent1Idx];
        const std::shared_ptr<Genome> g2 = parentGenomes[parent2Idx];

        if (g1->empty() || g2->empty()) {
            std::cout << "invalid genome" << std::endl;
            assert(false);
        }

        // auto overlayWithSliceOf = [&](std::unique_ptr<Genome> target, const Genome &gShorter) {
        //     uint16_t index0 = randomUint(0, gShorter.size() - 1);
        //     uint16_t index1 = randomUint(0, gShorter.size());
        //     if (index0 > index1) {
        //         std::swap(index0, index1);
        //     }
        //     target->overlayWithSliceOf(gShorter, index0, index1);

        //     // std::copy(gShorter.begin() + index0, gShorter.begin() + index1, genome.begin() + index0);
        // };

        if (sexualReproduction) {
            if (g1->size() > g2->size()) {
                uint16_t index0 = randomUint(0, g2->size() - 1);
                uint16_t index1 = randomUint(0, g2->size());
                if (index0 > index1) {
                    std::swap(index0, index1);
                }
                genome->clone(g1);
                genome->overlayWithSliceOf(g2, index0, index1);
                // genome = g1;
                // overlayWithSliceOf(genome, g2);

                assert(!genome->empty());
            } else {
                uint16_t index0 = randomUint(0, g1->size() - 1);
                uint16_t index1 = randomUint(0, g1->size());
                if (index0 > index1) {
                    std::swap(index0, index1);
                }

                genome->clone(g2);
                genome->overlayWithSliceOf(g1, index0, index1);
                // genome = g2;
                // overlayWithSliceOf(genome, g1);
                
                assert(!genome->empty());
            }

            // Trim to length = average length of parents
            unsigned sum = g1->size() + g2->size();
            // If average length is not an integral number, add one half the time
            if ((sum & 1) && (randomUint() & 1)) {
                ++sum;
            }
            cropLength(genome, sum / 2);
            assert(!genome->empty());
        } else {
            genome->clone(g2);
            assert(!genome->empty());
        }

        mutator.mutate(*genome);
        return genome;
    }

    // If the genome is longer than the prescribed length, and if it's longer
    // than one gene, then we remove genes from the front or back. This is
    // used only when the simulator is configured to allow genomes of
    // unequal lengths during a simulation.
    void GenomeBuilder::cropLength(std::shared_ptr<Genome> genome, unsigned length)
    {
        if (genome->size() > length && length > 0) {
            const auto genesToRemove = genome->size() - length;
            if (randomUint() / (float)RANDOM_UINT_MAX < 0.5) {
                genome->erase(genesToRemove);
            } else {
                genome->eraseBack(genesToRemove);
            }
        }
    }

} // namespace BS
