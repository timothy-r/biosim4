#include "challengeTypes.h"
#include "../../include/individual.h"
#include "../../../common/include/grid.h"

namespace BS::Challenges {

std::pair<bool, float> NeighborCountChallenge::evaluateSurvivor(const Individual &indiv, const Grid &grid) const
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

std::pair<bool, float> CenterSparseChallenge::evaluateSurvivor(const Individual &indiv, const Grid &grid) const
{
    const auto sizeX = grid.sizeX();
    const auto sizeY = grid.sizeY();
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

std::pair<bool, float> PairsChallenge::evaluateSurvivor(const Individual &indiv, const Grid &grid) const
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

} // namespace BS::Challenges
