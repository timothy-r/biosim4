#include "challengeTypes.h"
#include "../../include/individual.h"
#include "../../include/people.h"
#include "../../../common/include/grid.h"
#include "../../../common/include/random.h"

#include <algorithm>
#include <cstdlib>
#include <limits>

namespace BS::Challenges {

void RadioactiveWallsChallenge::recordStep(People &people, const Grid &grid, unsigned simStep,
                                           unsigned stepsPerGeneration, RandomUintGenerator &generator) const
{
    const auto population = people.populationSize();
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
}

std::pair<bool, float> RadioactiveWallsChallenge::evaluateSurvivor(const Individual &, const Grid &) const
{
    return { true, 1.0 };
}

void TouchAnyWallChallenge::recordStep(People &people, const Grid &grid, unsigned, unsigned, RandomUintGenerator &) const
{
    const auto population = people.populationSize();
    for (unsigned index = 1; index <= population; ++index) {
        auto &individual = people[index];
        if (grid.isBorder(individual.loc)) {
            individual.challengeBits = 1;
        }
    }
}

std::pair<bool, float> TouchAnyWallChallenge::evaluateSurvivor(const Individual &indiv, const Grid &) const
{
    const bool touchedWall = indiv.challengeBits != 0;
    return {touchedWall, touchedWall ? 1.0f : 0.0f};
}

void LocationSequenceChallenge::recordStep(People &people, const Grid &grid, unsigned,
                                           unsigned, RandomUintGenerator &) const
{
    const auto population = people.populationSize();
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
}

std::pair<bool, float> LocationSequenceChallenge::evaluateSurvivor(const Individual &indiv, const Grid &) const
{
    unsigned count = 0;
    unsigned bits = indiv.challengeBits;
    unsigned maxNumberOfBits = sizeof(bits) * 8;

    for (unsigned n = 0; n < maxNumberOfBits; ++n) {
        if ((bits & (1U << n)) != 0) {
            ++count;
        }
    }
    if (count > 0) {
        return { true, count / (float)maxNumberOfBits };
    } else {
        return { false, 0.0 };
    }
}

} // namespace BS::Challenges
