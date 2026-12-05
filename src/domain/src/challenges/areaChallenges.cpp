#include "challengeTypes.h"
#include "../../include/individual.h"
#include "../../../common/include/grid.h"

#include <algorithm>
#include <cassert>

namespace BS::Challenges {

std::pair<bool, float> CircleChallenge::evaluateSurvivor(const Individual &indiv, const Grid &grid) const
{
    const auto sizeX = grid.sizeX();
    const auto sizeY = grid.sizeY();
    Coord safeCenter { (int16_t)(sizeX / 4.0), (int16_t)(sizeY / 4.0) };
    float radius = sizeX / 4.0;

    Coord offset = safeCenter - indiv.loc;
    float distance = offset.length();
    return distance <= radius ?
          std::pair<bool, float> { true, (radius - distance) / radius }
        : std::pair<bool, float> { false, 0.0 };
}

std::pair<bool, float> RightHalfChallenge::evaluateSurvivor(const Individual &indiv, const Grid &grid) const
{
    const auto sizeX = grid.sizeX();
    return indiv.loc.x > sizeX / 2 ?
          std::pair<bool, float> { true, 1.0 }
        : std::pair<bool, float> { false, 0.0 };
}

std::pair<bool, float> RightQuarterChallenge::evaluateSurvivor(const Individual &indiv, const Grid &grid) const
{
    const auto sizeX = grid.sizeX();
    return indiv.loc.x > sizeX / 2 + sizeX / 4 ?
          std::pair<bool, float> { true, 1.0 }
        : std::pair<bool, float> { false, 0.0 };
}

std::pair<bool, float> LeftEighthChallenge::evaluateSurvivor(const Individual &indiv, const Grid &grid) const
{
    const auto sizeX = grid.sizeX();
    return indiv.loc.x < sizeX / 8 ?
          std::pair<bool, float> { true, 1.0 }
        : std::pair<bool, float> { false, 0.0 };
}

std::pair<bool, float> CenterWeightedChallenge::evaluateSurvivor(const Individual &indiv, const Grid &grid) const
{
    const auto sizeX = grid.sizeX();
    const auto sizeY = grid.sizeY();
    Coord safeCenter { (int16_t)(sizeX / 2.0), (int16_t)(sizeY / 2.0) };
    float radius = sizeX / 3.0;

    Coord offset = safeCenter - indiv.loc;
    float distance = offset.length();
    return distance <= radius ?
          std::pair<bool, float> { true, (radius - distance) / radius }
        : std::pair<bool, float> { false, 0.0 };
}

std::pair<bool, float> CenterUnweightedChallenge::evaluateSurvivor(const Individual &indiv, const Grid &grid) const
{
    const auto sizeX = grid.sizeX();
    const auto sizeY = grid.sizeY();
    Coord safeCenter { (int16_t)(sizeX / 2.0), (int16_t)(sizeY / 2.0) };
    float radius = sizeX / 3.0;

    Coord offset = safeCenter - indiv.loc;
    float distance = offset.length();
    return distance <= radius ?
          std::pair<bool, float> { true, 1.0 }
        : std::pair<bool, float> { false, 0.0 };
}

std::pair<bool, float> CornerChallenge::evaluateSurvivor(const Individual &indiv, const Grid &grid) const
{
    const auto sizeX = grid.sizeX();
    assert(sizeX == grid.sizeY());
    const float radius = sizeX / 8.0;
    return grid.distanceToNearestCorner(indiv.loc) <= radius
        ? std::pair<bool, float>{true, 1.0f}
        : std::pair<bool, float>{false, 0.0f};
}

std::pair<bool, float> CornerWeightedChallenge::evaluateSurvivor(const Individual &indiv, const Grid &grid) const
{
    const auto sizeX = grid.sizeX();
    assert(sizeX == grid.sizeY());
    const float radius = sizeX / 4.0;
    const float distance = grid.distanceToNearestCorner(indiv.loc);
    return distance <= radius
        ? std::pair<bool, float>{true, (radius - distance) / radius}
        : std::pair<bool, float>{false, 0.0f};
}

std::pair<bool, float> AgainstAnyWallChallenge::evaluateSurvivor(const Individual &indiv, const Grid &grid) const
{
    return grid.isBorder(indiv.loc)
        ? std::pair<bool, float>{true, 1.0f}
        : std::pair<bool, float>{false, 0.0f};
}

std::pair<bool, float> MigrateDistanceChallenge::evaluateSurvivor(const Individual &indiv, const Grid &grid) const
{
    const auto sizeX = grid.sizeX();
    const auto sizeY = grid.sizeY();
    float distance = indiv.distanceMoved() / (float)(std::max(sizeX, sizeY));
    return { true, distance };
}

std::pair<bool, float> EastWestEighthsChallenge::evaluateSurvivor(const Individual &indiv, const Grid &grid) const
{
    const auto sizeX = grid.sizeX();
    return indiv.loc.x < sizeX / 8 || indiv.loc.x >= sizeX - sizeX / 8 ?
          std::pair<bool, float> { true, 1.0 }
        : std::pair<bool, float> { false, 0.0 };
}

std::pair<bool, float> NearBarrierChallenge::evaluateSurvivor(const Individual &indiv, const Grid &grid) const
{
    const auto sizeX = grid.sizeX();
    const float radius = sizeX / 2;
    const auto distance = grid.distanceToNearestBarrierCenter(indiv.loc);
    if (distance && *distance <= radius) {
        return { true, 1.0 - (*distance / radius) };
    }
    return { false, 0.0 };
}

} // namespace BS::Challenges
