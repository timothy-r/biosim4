#include "challengeTypes.h"
#include "../../include/individual.h"
#include "../../../common/include/grid.h"
#include "../../include/altruismSettings.h"

#include <cstdint>

namespace BS::Challenges {

std::pair<bool, float> AltruismSacrificeChallenge::evaluateSurvivor(const Individual &indiv, const Grid &grid) const
{
    const auto sizeX = grid.sizeX();
    const auto sizeY = grid.sizeY();
    float radius = sizeX / 4.0; // in 128^2 world, holds 804 agents

    float distance = (Coord(sizeX - sizeX / 4, sizeY - sizeY / 4) - indiv.loc).length();
    if (distance <= radius) {
        return { true, (radius - distance) / radius };
    } else {
        return { false, 0.0 };
    }
}

const Challenge *AltruismChallenge::sacrificeRule(unsigned completedGeneration,
                                                 const AltruismSettings &settings) const
{
    const auto offspringGeneration = static_cast<std::uint64_t>(completedGeneration) + 1;
    return offspringGeneration >= settings.firstKinGeneration ? &sacrifice : nullptr;
}

} // namespace BS::Challenges
