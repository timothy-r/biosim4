#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <vector>

#include "altruismSettings.h"

namespace BS {

class Challenge;
class Genome;
class Grid;
class People;
enum class GenomeComparisonMethod : unsigned;
struct RandomUintGenerator;

class ParentSelector {
public:
    struct AltruismCounts {
        std::size_t eligible;
        std::size_t sacrificed;
        std::size_t saved;
    };

    struct Selection {
        std::vector<std::shared_ptr<Genome>> genomes;
        std::optional<AltruismCounts> altruism;
    };

    ParentSelector(const Grid &grid, const People &people);

    // Returns genomes in descending fitness order. Kinship can include a genome more than once.
    Selection select(const Challenge &challenge, unsigned generation,
                     GenomeComparisonMethod comparisonMethod, RandomUintGenerator &generator,
                     const AltruismSettings &altruism = {}) const;

private:
    const Grid &grid;
    const People &people;
};

} // namespace BS
