#include "../include/parentSelector.h"
#include "../include/challenge.h"
#include "../include/people.h"
#include "../../common/include/grid.h"
#include "../../common/include/random.h"

#include <initializer_list>

#include <catch2/catch_test_macros.hpp>

namespace BS {

TEST_CASE("Altruism keeps its random draw count even when there are no eligible parents",
          "[Domain][ParentSelection][Altruism]")
{
    Grid grid;
    grid.init(12, 8);
    People people{grid};
    people.init(1);
    auto genome = std::make_shared<Genome>();
    genome->add(Gene{SENSOR, LOC_X, ACTION, MOVE_Y, 8192});
    people[1].initialize(1, {9, 6}, genome, Dir{Compass::N}, 7, 4);
    REQUIRE_FALSE(people[1].nnet.connections.empty());

    RandomUintGenerator generator;
    generator.initialize(true, 12345);
    auto expected = generator;
    for (unsigned draw = 0; draw < 10; ++draw) {
        expected();
    }

    const auto challenge = Challenge::fromId(Challenge::Altruism).value();
    const auto selection = ParentSelector{grid, people}.select(
        challenge, 11, GenomeComparisonMethod::HammingBits, generator);
    CHECK(selection.genomes.empty());
    REQUIRE(selection.altruism.has_value());
    CHECK(selection.altruism->eligible == 0);
    CHECK(selection.altruism->sacrificed == 1);
    CHECK(selection.altruism->saved == 0);
    CHECK(generator() == expected());
}

namespace {

class ParentSelectionFixture {
protected:
    ParentSelectionFixture()
    {
        grid.init(12, 8);
        generator.initialize(true, 12345);
    }

    std::shared_ptr<Genome> place(uint16_t index, Coord location, std::initializer_list<int16_t> weights)
    {
        auto genome = std::make_shared<Genome>();
        for (const auto weight : weights) {
            genome->add(Gene{SENSOR, LOC_X, ACTION, MOVE_Y, weight});
        }
        people[index].initialize(index, location, genome, Dir{Compass::N}, 7, 4);
        REQUIRE(grid.set(location, index));
        REQUIRE_FALSE(people[index].nnet.connections.empty());
        return genome;
    }

    ParentSelector::Selection select(Challenge::Id id, unsigned generation, const AltruismSettings &settings = {})
    {
        return ParentSelector{grid, people}.select(
            Challenge::fromId(id).value(), generation, GenomeComparisonMethod::HammingBits, generator, settings);
    }

    Grid grid;
    People people{grid};
    RandomUintGenerator generator;
};

} // namespace

TEST_CASE_METHOD(ParentSelectionFixture, "ParentSelector returns every eligible genome in fitness order",
                 "[Domain][ParentSelection]")
{
    people.init(3);
    const auto lowest = place(1, {9, 4}, {4096});
    const auto highest = place(2, {6, 4}, {8192});
    const auto middle = place(3, {8, 4}, {16384});

    const auto selection = select(Challenge::CenterWeighted, 0);
    const std::vector<std::shared_ptr<Genome>> expected{highest, middle, lowest};
    CHECK(selection.genomes == expected);
    CHECK_FALSE(selection.altruism.has_value());
}

TEST_CASE_METHOD(ParentSelectionFixture, "Kinship search wraps around to reach the only matching parent",
                 "[Domain][ParentSelection][Altruism]")
{
    people.init(3);
    const auto matching = place(1, {3, 2}, {8192});
    const auto unrelated = place(2, {4, 2}, {-8193});
    const auto sacrifice = place(3, {9, 6}, {8192});
    REQUIRE(sacrifice->similarity(unrelated, GenomeComparisonMethod::HammingBits) < 0.7f);

    auto expectedGenerator = generator;
    unsigned startsAfterMatch = 0;
    for (unsigned pass = 0; pass < 10; ++pass) {
        startsAfterMatch += expectedGenerator(0, 1);
    }
    REQUIRE(startsAfterMatch > 0);

    const auto beforeKinSelection = select(Challenge::Altruism, 10);
    CHECK_FALSE(beforeKinSelection.altruism.has_value());
    CHECK(beforeKinSelection.genomes.size() == 2);

    const auto selection = select(Challenge::Altruism, 11);
    CHECK(selection.genomes == std::vector<std::shared_ptr<Genome>>(10, matching));
    REQUIRE(selection.altruism.has_value());
    CHECK(selection.altruism->eligible == 2);
    CHECK(selection.altruism->sacrificed == 1);
    CHECK(selection.altruism->saved == 10);
    CHECK(generator() == expectedGenerator());
}

TEST_CASE_METHOD(ParentSelectionFixture, "Altruism applies the configured kin threshold and matching passes",
                 "[Domain][ParentSelection][Altruism]")
{
    people.init(2);
    const auto parent = place(1, {3, 2}, {8192});
    place(2, {9, 6}, {-8193});

    const auto before = select(Challenge::Altruism, 1, {3, 1.0f, 2});
    CHECK_FALSE(before.altruism.has_value());
    CHECK(before.genomes == std::vector<std::shared_ptr<Genome>>{parent});

    const auto strict = select(Challenge::Altruism, 2, {3, 1.0f, 2});
    REQUIRE(strict.altruism.has_value());
    CHECK(strict.genomes.empty());

    const auto relaxed = select(Challenge::Altruism, 2, {3, 0.0f, 2});
    REQUIRE(relaxed.altruism.has_value());
    CHECK(relaxed.altruism->saved == 2);
    CHECK(relaxed.genomes == std::vector<std::shared_ptr<Genome>>(2, parent));
}

TEST_CASE_METHOD(ParentSelectionFixture, "Kinship includes a similarity of exactly 0.7",
                 "[Domain][ParentSelection][Altruism]")
{
    bool qualifies = false;
    SECTION("Exactly at the cutoff")
    {
        qualifies = true;
    }
    SECTION("One more mismatching bit puts the genome below the cutoff")
    {
    }

    people.init(2);
    const auto parent = place(1, {3, 2}, {8192, 8192, 8192, 8192, 8192});
    // 24 differing bits give 0.7 under Hamming Bits scoring on five genes.
    const int16_t thirdWeight = qualifies ? 8192 : 8193;
    const auto sacrifice = place(2, {9, 6}, {-8193, 8447, thirdWeight, 8192, 8192});
    const auto similarity = sacrifice->similarity(parent, GenomeComparisonMethod::HammingBits);
    if (qualifies) {
        REQUIRE(similarity == 0.7f);
    } else {
        REQUIRE(similarity < 0.7f);
    }

    const auto selection = select(Challenge::Altruism, 11);
    const unsigned expectedParents = qualifies ? 10 : 0;
    CHECK(selection.genomes == std::vector<std::shared_ptr<Genome>>(expectedParents, parent));
    REQUIRE(selection.altruism.has_value());
    CHECK(selection.altruism->saved == expectedParents);
}

TEST_CASE_METHOD(ParentSelectionFixture, "Altruism without sacrifices saves no parents and makes no draws",
                 "[Domain][ParentSelection][Altruism]")
{
    people.init(2);
    place(1, {3, 2}, {8192});
    place(2, {4, 2}, {16384});
    auto expectedGenerator = generator;

    const auto selection = select(Challenge::Altruism, 11);
    CHECK(selection.genomes.empty());
    REQUIRE(selection.altruism.has_value());
    CHECK(selection.altruism->eligible == 2);
    CHECK(selection.altruism->sacrificed == 0);
    CHECK(selection.altruism->saved == 0);
    CHECK(generator() == expectedGenerator());
}

} // namespace BS
