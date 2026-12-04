#include "../include/genomeMutator.h"
#include "../include/genome.h"
#include "../include/action.h"
#include "../include/sensor.h"
#include "../../common/include/random.h"

#include <catch2/catch_test_macros.hpp>

namespace BS {

TEST_CASE("A seeded point mutation preserves the selected bit and next random draw",
          "[GenomeMutator][GenomeMutation]")
{
    RandomUintGenerator generator;
    generator.initialize(true, 9000);
    auto expected = generator;
    for (unsigned draw = 0; draw < 7; ++draw) {
        expected();
    }

    Genome genome;
    genome.add(Gene{SENSOR, LOC_X, ACTION, MOVE_X, 1024});
    GenomeMutator{generator, {8, 1.0, 0.0, 0.0}}.mutate(genome);

    // This seed flips weight bit 14 after the unused legacy draw.
    const std::vector<Gene> expectedGenes{{SENSOR, LOC_X, ACTION, MOVE_X, 17408}};
    CHECK(genome.genes() == expectedGenes);
    CHECK(generator() == expected());
}

} // namespace BS
