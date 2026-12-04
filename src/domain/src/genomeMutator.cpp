#include "../include/genomeMutator.h"
#include "../include/genome.h"
#include "../../common/include/random.h"

#include <cassert>

namespace BS {

GenomeMutator::GenomeMutator(RandomUintGenerator &generator, const Settings &settings)
    : generator{generator}, settings{settings}
{
}

void GenomeMutator::mutate(Genome &genome) const
{
    mutateLength(genome);
    assert(!genome.empty());

    for (std::size_t attempt = 0; attempt < genome.size(); ++attempt) {
        if (generator() / static_cast<float>(RANDOM_UINT_MAX) < settings.pointMutationRate) {
            flipRandomBit(genome);
        }
    }

    assert(!genome.empty());
    assert(genome.size() <= settings.maxGenomeLength);
}

void GenomeMutator::mutateLength(Genome &genome) const
{
    const auto probability = static_cast<float>(settings.insertionDeletionRate);
    if (generator() / static_cast<float>(RANDOM_UINT_MAX) < probability) {
        if (generator() / static_cast<float>(RANDOM_UINT_MAX) < settings.deletionRatio) {
            if (genome.size() > 1) {
                genome.eraseAt(generator(0, genome.size() - 1));
            }
        } else if (genome.size() < settings.maxGenomeLength) {
            genome.add(Gene::random(generator));
        }
    }
}

void GenomeMutator::flipRandomBit(Genome &genome) const
{
    // Retain the unused draw so existing seeds produce the same mutations.
    (void)generator(0, genome.size() - 1);
    const auto element = generator(0, genome.size() - 1);
    const auto bit = static_cast<uint8_t>(1U << generator(0, 7));
    const float chance = generator() / static_cast<float>(RANDOM_UINT_MAX);
    auto &gene = genome.geneAt(element);

    if (chance < 0.2) {
        gene.sourceType ^= 1;
    } else if (chance < 0.4) {
        gene.sinkType ^= 1;
    } else if (chance < 0.6) {
        gene.sourceNum ^= bit;
    } else if (chance < 0.8) {
        gene.sinkNum ^= bit;
    } else {
        gene.weight ^= 1U << generator(1, 15);
    }
}

} // namespace BS
