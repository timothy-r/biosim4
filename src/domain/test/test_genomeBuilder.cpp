#include "../include/genomeBuilder.h"
#include "../include/action.h"
#include "../include/sensor.h"
#include "../../common/include/random.h"

#include <algorithm>

#include <catch2/catch_test_macros.hpp>

namespace BS {

    TEST_CASE("TestMakeRandomGenome","[GenomeBuilder]") {
        
        RandomUintGenerator randomUint;
        randomUint.initialize(true, 12345678);

        unsigned min = 24;
        unsigned max = 24;
         
        unsigned genomeMaxLength = 300; 
        double pointMutationRate = 0.001;
        double geneInsertionDeletionRate = 0.0;
        double deletionRatio = 0.5;
        bool sexualReproduction = true;
        bool chooseParentsByFitness = true;

        GenomeBuilder b = GenomeBuilder(
            randomUint,
            min,
            max,
            genomeMaxLength,
            pointMutationRate,
            geneInsertionDeletionRate,
            deletionRatio,
            sexualReproduction,
            chooseParentsByFitness
        );
        
        const std::shared_ptr<Genome> genome = b.makeRandomGenome();

        CHECK(genome->size() >= min);
        CHECK(genome->size() <= max);
        bool sourceTypeResult = false;
        bool sinkTypeResult = false;

        for (Gene gene : genome->genes()) {
            sourceTypeResult = (gene.sourceType == SENSOR || gene.sourceType == NEURON);
            CHECK(sourceTypeResult);
            
            sinkTypeResult = (gene.sinkType == NEURON || gene.sinkType == ACTION);
            CHECK(sinkTypeResult);
        }
    }

namespace {

std::shared_ptr<Genome> repeatedGene(Gene gene, unsigned count)
{
    auto genome = std::make_shared<Genome>();
    for (unsigned index = 0; index < count; ++index) {
        genome->add(gene);
    }
    return genome;
}

constexpr Gene firstParentGene{SENSOR, LOC_X, ACTION, MOVE_X, 1024};
constexpr Gene secondParentGene{SENSOR, LOC_Y, ACTION, MOVE_Y, 2048};

} // namespace

TEST_CASE("Asexual inheritance copies the parent's genome independently", "[GenomeBuilder]")
{
    RandomUintGenerator generator;
    generator.initialize(true, 12345);
    GenomeBuilder builder(generator, 1, 8, 8, 0.0, 0.0, 0.0, false, false);
    const auto parent = repeatedGene(firstParentGene, 3);

    const auto child = builder.generateChildGenome({parent});

    CHECK(child != parent);
    CHECK(child->genes() == parent->genes());
    child->geneAt(0) = secondParentGene;
    CHECK(parent->geneAt(0) == firstParentGene);
}

TEST_CASE("Sexual inheritance combines parental genes at their average genome length", "[GenomeBuilder]")
{
    RandomUintGenerator generator;
    generator.initialize(true, 12345);
    GenomeBuilder builder(generator, 1, 8, 8, 0.0, 0.0, 0.0, true, true);
    const auto shortParent = repeatedGene(firstParentGene, 2);
    const auto longParent = repeatedGene(secondParentGene, 6);

    bool sawCombinedGenome = false;
    for (unsigned sample = 0; sample < 16; ++sample) {
        const auto child = builder.generateChildGenome({shortParent, longParent});
        REQUIRE(child->size() == 4);
        bool containsFirst = false;
        bool containsSecond = false;
        for (const Gene &gene : child->genes()) {
            containsFirst |= gene == firstParentGene;
            containsSecond |= gene == secondParentGene;
            CHECK((gene == firstParentGene || gene == secondParentGene));
        }
        sawCombinedGenome |= containsFirst && containsSecond;
    }
    CHECK(sawCombinedGenome);
    CHECK(shortParent->size() == 2);
    CHECK(longParent->size() == 6);
}

TEST_CASE("GenomeBuilder can sample parent entries beyond the 16-bit index range", "[GenomeBuilder]")
{
    constexpr unsigned firstWideIndex = 65536;
    constexpr unsigned poolSize = 2 * firstWideIndex;
    RandomUintGenerator generator;
    generator.initialize(true, 12345);
    GenomeBuilder builder(generator, 1, 8, 8, 0.0, 0.0, 0.0, false, false);
    const auto parent = repeatedGene(firstParentGene, 1);
    const auto distantParent = repeatedGene(secondParentGene, 1);
    std::vector<std::shared_ptr<Genome>> pool(poolSize, distantParent);
    std::fill_n(pool.begin(), firstWideIndex, parent);

    bool choseWideIndex = false;
    for (unsigned attempt = 0; attempt < 16; ++attempt) {
        choseWideIndex |= builder.generateChildGenome(pool)->geneAt(0) == secondParentGene;
    }
    CHECK(choseWideIndex);
}

TEST_CASE("Genome insertion preserves inherited genes and respects the configured maximum", "[GenomeBuilder]")
{
    RandomUintGenerator generator;
    generator.initialize(true, 12345);
    GenomeBuilder builder(generator, 1, 3, 3, 0.0, 1.0, 0.0, false, false);
    const auto belowLimit = repeatedGene(firstParentGene, 2);
    const auto atLimit = repeatedGene(firstParentGene, 3);

    const auto child = builder.generateChildGenome({belowLimit});
    REQUIRE(child->size() == 3);
    CHECK(child->geneAt(0) == firstParentGene);
    CHECK(child->geneAt(1) == firstParentGene);
    CHECK(belowLimit->size() == 2);
    CHECK(builder.generateChildGenome({atLimit})->genes() == atLimit->genes());
}

TEST_CASE("Genome deletion preserves at least one inherited gene", "[GenomeBuilder]")
{
    RandomUintGenerator generator;
    generator.initialize(true, 12345);
    GenomeBuilder builder(generator, 1, 8, 8, 0.0, 1.0, 1.0, false, false);
    const auto threeGenes = repeatedGene(firstParentGene, 3);
    const auto oneGene = repeatedGene(secondParentGene, 1);

    const auto child = builder.generateChildGenome({threeGenes});
    CHECK(child->genes() == std::vector<Gene>{firstParentGene, firstParentGene});
    CHECK(threeGenes->size() == 3);
    CHECK(builder.generateChildGenome({oneGene})->genes() == oneGene->genes());
}

TEST_CASE("No-op offspring mutations preserve the seeded random draw count", "[GenomeBuilder][GenomeMutation]")
{
    unsigned parentLength = 3;
    double insertionDeletionRate = 0.0;
    double deletionRatio = 0.0;
    unsigned lengthMutationDraws = 1;

    SECTION("Mutation is disabled")
    {
    }
    SECTION("Insertion is blocked at the maximum length")
    {
        insertionDeletionRate = 1.0;
        lengthMutationDraws = 2;
    }
    SECTION("Deletion is blocked at one gene")
    {
        parentLength = 1;
        insertionDeletionRate = 1.0;
        deletionRatio = 1.0;
        lengthMutationDraws = 2;
    }

    RandomUintGenerator generator;
    generator.initialize(true, 12345);
    auto expectedGenerator = generator;
    const unsigned expectedDraws = 2 + lengthMutationDraws + parentLength;
    for (unsigned draw = 0; draw < expectedDraws; ++draw) {
        expectedGenerator();
    }

    GenomeBuilder builder(generator, 1, 3, 3, 0.0, insertionDeletionRate, deletionRatio, false, false);
    const auto parent = repeatedGene(firstParentGene, parentLength);
    const auto child = builder.generateChildGenome({parent});
    CHECK(child->genes() == parent->genes());
    CHECK(generator() == expectedGenerator());
}

TEST_CASE("A forced single-gene point mutation changes the child without modifying the parent", "[GenomeBuilder]")
{
    RandomUintGenerator generator;
    generator.initialize(true, 12345);
    GenomeBuilder builder(generator, 1, 8, 8, 1.0, 0.0, 0.0, false, false);
    const auto parent = repeatedGene(firstParentGene, 1);

    const auto child = builder.generateChildGenome({parent});

    REQUIRE(child->size() == 1);
    CHECK_FALSE(child->geneAt(0) == firstParentGene);
    CHECK(parent->geneAt(0) == firstParentGene);
}

} // namespace BS
