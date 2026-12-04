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

} // namespace BS
