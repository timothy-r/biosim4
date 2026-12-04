#include "../include/challenge.h"
#include "../include/individual.h"
#include "../include/people.h"
#include "../../common/include/grid.h"
#include "../../common/include/random.h"

#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <limits>

namespace BS {

Challenge::Challenge(Id id) : challengeId{id}
{
}

std::optional<Challenge> Challenge::fromId(unsigned id)
{
    // The original IDs are contiguous, with unweighted center survival added at 40.
    if (id <= AltruismSacrifice || id == CenterUnweighted) {
        return Challenge(static_cast<Id>(id));
    }
    return std::nullopt;
}

Challenge::Id Challenge::id() const
{
    return challengeId;
}

void Challenge::recordStep(People &people, const Grid &grid, unsigned simStep,
                           unsigned stepsPerGeneration, RandomUintGenerator &generator) const
{
    const auto population = people.populationSize();
    switch (challengeId) {
    case RadioactiveWalls: {
        const auto width = grid.sizeX();
        const int radioactiveX = simStep < stepsPerGeneration / 2 ? 0 : width - 1;
        for (unsigned index = 1; index <= population; ++index) {
            const auto &individual = people[index];
            if (!individual.alive) {
                continue;
            }

            const int distance = std::abs(individual.loc.x - radioactiveX);
            if (distance < width / 2) {
                // The active wall is lethal and still consumes one random draw.
                const float draw = generator() / static_cast<float>(RANDOM_UINT_MAX);
                if (distance == 0 || draw < static_cast<float>(1.0 / distance)) {
                    people.queueForDeath(individual);
                }
            }
        }
        break;
    }

    case TouchAnyWall:
        for (unsigned index = 1; index <= population; ++index) {
            auto &individual = people[index];
            if (grid.isBorder(individual.loc)) {
                individual.challengeBits = 1;
            }
        }
        break;

    case LocationSequence: {
        constexpr float radius = 9.0f;
        const auto &centers = grid.getBarrierCenters();
        const auto trackableCenters = std::min<std::size_t>(centers.size(), std::numeric_limits<unsigned>::digits);
        for (unsigned index = 1; index <= population; ++index) {
            auto &individual = people[index];
            for (std::size_t center = 0; center < trackableCenters; ++center) {
                const unsigned bit = 1U << center;
                if ((individual.challengeBits & bit) != 0) {
                    continue;
                }

                // Only the next unvisited center can count on this step.
                if ((individual.loc - centers[center]).length() <= radius) {
                    individual.challengeBits |= bit;
                }
                break;
            }
        }
        break;
    }

    default:
        break;
    }
}

std::pair<bool, float> Challenge::evaluate(const Individual &indiv, const Grid &grid) const
{
    if (!indiv.alive) {
        return { false, 0.0 };
    }

    const auto sizeX = grid.sizeX();
    const auto sizeY = grid.sizeY();

    switch (challengeId) {

    // Survivors are those inside the circular area defined by
    // safeCenter and radius
    case Circle:
        {
            Coord safeCenter { (int16_t)(sizeX / 4.0), (int16_t)(sizeY / 4.0) };
            float radius = sizeX / 4.0;

            Coord offset = safeCenter - indiv.loc;
            float distance = offset.length();
            return distance <= radius ?
                  std::pair<bool, float> { true, (radius - distance) / radius }
                : std::pair<bool, float> { false, 0.0 };
        }

    // Survivors are all those on the right side of the arena
    case RightHalf:
        return indiv.loc.x > sizeX / 2 ?
              std::pair<bool, float> { true, 1.0 }
            : std::pair<bool, float> { false, 0.0 };

    // Survivors are all those on the right quarter of the arena
    case RightQuarter:
        return indiv.loc.x > sizeX / 2 + sizeX / 4 ?
              std::pair<bool, float> { true, 1.0 }
            : std::pair<bool, float> { false, 0.0 };

    // Survivors are all those on the left eighth of the arena
    case LeftEighth:
        return indiv.loc.x < sizeX / 8 ?
              std::pair<bool, float> { true, 1.0 }
            : std::pair<bool, float> { false, 0.0 };

    // Count the agent itself when evaluating an interior agent's neighborhood.
    case NeighborCount:
        {
            if (grid.isBorder(indiv.loc)) {
                return { false, 0.0 };
            }

            constexpr float radius = 1.5f;
            constexpr unsigned minNeighbors = 2;
            constexpr unsigned maxNeighbors = 22;
            const auto occupiedCells = grid.countNeighborhood(indiv.loc, radius).occupied;
            return occupiedCells >= minNeighbors && occupiedCells <= maxNeighbors
                ? std::pair<bool, float>{true, 1.0f}
                : std::pair<bool, float>{false, 0.0f};
        }

    // Survivors are those within the specified radius of the center. The score
    // is linearly weighted by distance from the center.
    case CenterWeighted:
        {
            Coord safeCenter { (int16_t)(sizeX / 2.0), (int16_t)(sizeY / 2.0) };
            float radius = sizeX / 3.0;

            Coord offset = safeCenter - indiv.loc;
            float distance = offset.length();
            return distance <= radius ?
                  std::pair<bool, float> { true, (radius - distance) / radius }
                : std::pair<bool, float> { false, 0.0 };
        }

    // Survivors are those within the specified radius of the center
    case CenterUnweighted:
        {
            Coord safeCenter { (int16_t)(sizeX / 2.0), (int16_t)(sizeY / 2.0) };
            float radius = sizeX / 3.0;

            Coord offset = safeCenter - indiv.loc;
            float distance = offset.length();
            return distance <= radius ?
                  std::pair<bool, float> { true, 1.0 }
                : std::pair<bool, float> { false, 0.0 };
        }

    // Survivors are those within the specified outer radius of the center and with
    // the specified number of neighbors in the specified inner radius.
    // The score is not weighted by distance from the center.
    case CenterSparse:
        {
            Coord safeCenter { (int16_t)(sizeX / 2.0), (int16_t)(sizeY / 2.0) };
            float outerRadius = sizeX / 4.0;
            float innerRadius = 1.5;
            unsigned minNeighbors = 5;  // includes self
            unsigned maxNeighbors = 8;

            Coord offset = safeCenter - indiv.loc;
            float distance = offset.length();
            if (distance <= outerRadius) {
                const auto count = grid.countNeighborhood(indiv.loc, innerRadius).occupied;
                if (count >= minNeighbors && count <= maxNeighbors) {
                    return { true, 1.0 };
                }
            }
            return { false, 0.0 };
        }

    // Survivors are those within the specified radius of any corner.
    // Assumes square arena.
    case Corner:
        {
            assert(sizeX == sizeY);
            const float radius = sizeX / 8.0;
            return grid.distanceToNearestCorner(indiv.loc) <= radius
                ? std::pair<bool, float>{true, 1.0f}
                : std::pair<bool, float>{false, 0.0f};
        }

    // Survivors are those within the specified radius of any corner. The score
    // is linearly weighted by distance from the corner point.
    case CornerWeighted:
        {
            assert(sizeX == sizeY);
            const float radius = sizeX / 4.0;
            const float distance = grid.distanceToNearestCorner(indiv.loc);
            return distance <= radius
                ? std::pair<bool, float>{true, (radius - distance) / radius}
                : std::pair<bool, float>{false, 0.0f};
        }

    // Radioactive walls can kill individuals during a step. All remaining
    // living individuals pass the end-of-generation check.
    case RadioactiveWalls:
        return { true, 1.0 };

    // Survivors are those touching any wall at the end of the generation
    case AgainstAnyWall:
        return grid.isBorder(indiv.loc)
            ? std::pair<bool, float>{true, 1.0f}
            : std::pair<bool, float>{false, 0.0f};

    // Wall contact is recorded during steps. Individuals that touched a wall
    // at any point in their lives pass.
    case TouchAnyWall:
        if (indiv.challengeBits != 0) {
            return { true, 1.0 };
        } else {
            return { false, 0.0 };
        }

    // Everybody survives and are candidate parents, but scored by how far
    // they migrated from their birth location.
    case MigrateDistance:
        {
            //unsigned requiredDistance = sizeX / 2.0;
            float distance = indiv.distanceMoved() / (float)(std::max(sizeX, sizeY));
            return { true, distance };
        }

    // Survivors are all those on the left or right eighths of the arena
    case EastWestEighths:
        return indiv.loc.x < sizeX / 8 || indiv.loc.x >= (sizeX - sizeX / 8)?
              std::pair<bool, float> { true, 1.0 }
            : std::pair<bool, float> { false, 0.0 };

    // Survivors are those within radius of any barrier center. Weighted by distance.
    case NearBarrier:
        {
            const float radius = sizeX / 2;
            const auto distance = grid.distanceToNearestBarrierCenter(indiv.loc);
            if (distance && *distance <= radius) {
                return { true, 1.0 - (*distance / radius) };
            }
            return { false, 0.0 };
        }

    // Survivors are those not touching a border and with exactly one neighbor which has no other neighbor
    case Pairs:
        {
            if (grid.isBorder(indiv.loc)) {
                return { false, 0.0 };
            }

            constexpr float radius = 1.5f;
            Coord partner{};
            unsigned neighbors = 0;
            grid.visitNeighborhood(indiv.loc, radius, [&](Coord cell) {
                if (cell != indiv.loc && grid.isOccupiedAt(cell)) {
                    partner = cell;
                    ++neighbors;
                }
            });
            if (neighbors != 1) {
                return { false, 0.0 };
            }

            bool partnerHasOtherNeighbors = false;
            grid.visitNeighborhood(partner, radius, [&](Coord cell) {
                if (cell != partner && cell != indiv.loc && grid.isOccupiedAt(cell)) {
                    partnerHasOtherNeighbors = true;
                }
            });
            return partnerHasOtherNeighbors
                ? std::pair<bool, float>{false, 0.0f}
                : std::pair<bool, float>{true, 1.0f};
        }

    // Survivors are those that contacted one or more specified locations in a sequence,
    // ranked by the number of locations contacted. There will be a bit set in their
    // challengeBits member for each location contacted.
    case LocationSequence:
        {
            unsigned count = 0;
            unsigned bits = indiv.challengeBits;
            unsigned maxNumberOfBits = sizeof(bits) * 8;

            for (unsigned n = 0; n < maxNumberOfBits; ++n) {
                if ((bits & (1 << n)) != 0) {
                    ++count;
                }
            }
            if (count > 0) {
                return { true, count / (float)maxNumberOfBits };
            } else {
                return { false, 0.0 };
            }
        }

    // Survivors are all those within the specified radius of the NE corner
    case AltruismSacrifice:
        {
            //float radius = sizeX / 3.0; // in 128^2 world, holds 1429 agents
            float radius = sizeX / 4.0; // in 128^2 world, holds 804 agents
            //float radius = sizeX / 5.0; // in 128^2 world, holds 514 agents

            float distance = (Coord(sizeX - sizeX / 4, sizeY - sizeY / 4) - indiv.loc).length();
            if (distance <= radius) {
                return { true, (radius - distance) / radius };
            } else {
                return { false, 0.0 };
            }
        }

    // Survivors are those inside the circular area defined by
    // safeCenter and radius
    case Altruism:
        {
            Coord safeCenter { (int16_t)(sizeX / 4.0), (int16_t)(sizeY / 4.0) };
            float radius = sizeX / 4.0; // in a 128^2 world, holds 3216

            Coord offset = safeCenter - indiv.loc;
            float distance = offset.length();
            return distance <= radius ?
                  std::pair<bool, float> { true, (radius - distance) / radius }
                : std::pair<bool, float> { false, 0.0 };
        }

    }
    assert(false);
    return {false, 0.0f};
}

} // namespace BS
