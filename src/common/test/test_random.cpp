#include "../include/random.h"

#include <catch2/catch_test_macros.hpp>

namespace BS {

TEST_CASE("Seeded random streams repeat independently", "[Random]")
{
    RandomUintGenerator defaultStream;
    defaultStream.initialize(true, 12345);
    RandomUintGenerator streamZero;
    streamZero.initialize(true, 12345, 0);
    RandomUintGenerator otherStream;
    otherStream.initialize(true, 12345, 1);
    RandomUintGenerator sameOtherStream;
    sameOtherStream.initialize(true, 12345, 1);

    const auto firstDefault = defaultStream();
    const auto firstOther = otherStream();
    CHECK(firstDefault == streamZero());
    CHECK(firstOther == sameOtherStream());
    CHECK(firstDefault != firstOther);
    CHECK(defaultStream() == streamZero());
    CHECK(otherStream() == sameOtherStream());
}

TEST_CASE("A bounded random draw can produce both endpoints", "[Random]")
{
    RandomUintGenerator generator;
    generator.initialize(true, 12345);
    bool sawLower = false;
    bool sawUpper = false;
    for (unsigned draw = 0; draw < 32; ++draw) {
        const auto value = generator(10, 11);
        REQUIRE(value >= 10);
        REQUIRE(value <= 11);
        sawLower |= value == 10;
        sawUpper |= value == 11;
    }
    CHECK(sawLower);
    CHECK(sawUpper);
}

TEST_CASE("A one-value random interval returns that value", "[Random]")
{
    RandomUintGenerator generator;
    generator.initialize(true, 12345);
    CHECK(generator(0, 0) == 0);
    CHECK(generator(17, 17) == 17);
    CHECK(generator(RANDOM_UINT_MAX, RANDOM_UINT_MAX) == RANDOM_UINT_MAX);
}

TEST_CASE("The full random interval matches the unbounded draw", "[Random]")
{
    RandomUintGenerator generator;
    generator.initialize(true, 12345);
    auto expected = generator;
    CHECK(generator(0, RANDOM_UINT_MAX) == expected());
    CHECK(generator() == expected());
}

} // namespace BS
