#include "../include/parentSelector.h"
#include "../include/challenge.h"
#include "../include/people.h"
#include "../../common/include/random.h"

#include <algorithm>
#include <cstdint>
#include <utility>

namespace BS {
namespace {

using ScoredParent = std::pair<uint16_t, float>;

std::vector<ScoredParent> selectKin(const std::vector<ScoredParent> &parents,
                                    const std::vector<uint16_t> &sacrifices, const People &people,
                                    GenomeComparisonMethod comparisonMethod, RandomUintGenerator &generator,
                                    const AltruismSettings &settings)
{
    std::vector<ScoredParent> kin;
    for (unsigned pass = 0; pass < settings.passesPerSacrifice; ++pass) {
        for (const auto sacrifice : sacrifices) {
            if (parents.empty()) {
                // The previous full-range draw advanced this stream even with no candidates.
                generator();
                continue;
            }

            const auto start = generator(0, static_cast<unsigned>(parents.size() - 1));
            const auto &sacrificedGenome = people[sacrifice].genome;
            for (std::size_t offset = 0; offset < parents.size(); ++offset) {
                const auto &parent = parents[(start + offset) % parents.size()];
                if (sacrificedGenome->similarity(people[parent.first].genome, comparisonMethod) >=
                    settings.similarityThreshold) {
                    kin.push_back(parent);
                    break;
                }
            }
        }
    }
    return kin;
}

} // namespace

ParentSelector::ParentSelector(const Grid &grid, const People &people) : grid{grid}, people{people}
{
}

ParentSelector::Selection ParentSelector::select(const Challenge &challenge, unsigned generation,
                                                 GenomeComparisonMethod comparisonMethod,
                                                 RandomUintGenerator &generator,
                                                 const AltruismSettings &altruism) const
{
    // The evaluated generation supplies parents for the next generation.
    const auto offspringGeneration = static_cast<uint64_t>(generation) + 1;
    const auto sacrifice = challenge.id() == Challenge::Altruism && offspringGeneration >= altruism.firstKinGeneration
        ? Challenge::fromId(Challenge::AltruismSacrifice)
        : std::nullopt;

    std::vector<ScoredParent> parents;
    std::vector<uint16_t> sacrifices;
    const auto population = people.populationSize();
    for (unsigned index = 1; index <= population; ++index) {
        const auto individualIndex = static_cast<uint16_t>(index);
        const auto &individual = people[individualIndex];
        if (individual.nnet.connections.empty()) {
            continue;
        }

        const auto [passed, fitness] = challenge.evaluate(individual, grid);
        if (passed) {
            parents.emplace_back(individualIndex, fitness);
        } else if (sacrifice && sacrifice->evaluate(individual, grid).first) {
            sacrifices.push_back(individualIndex);
        }
    }

    Selection result;
    if (sacrifice) {
        auto kin = selectKin(parents, sacrifices, people, comparisonMethod, generator, altruism);
        result.altruism = AltruismCounts{parents.size(), sacrifices.size(), kin.size()};
        parents = std::move(kin);
    }

    std::sort(parents.begin(), parents.end(), [](const ScoredParent &first, const ScoredParent &second) {
        return first.second > second.second;
    });
    result.genomes.reserve(parents.size());
    for (const auto &parent : parents) {
        result.genomes.push_back(people[parent.first].genome);
    }
    return result;
}

} // namespace BS
