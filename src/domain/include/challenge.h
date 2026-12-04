#pragma once

#include <optional>
#include <utility>

namespace BS {

class Grid;
class Individual;
class People;
struct RandomUintGenerator;

class Challenge {
public:
    // Numeric IDs used in configuration files.
    enum Id : unsigned {
        Circle = 0,
        RightHalf = 1,
        RightQuarter = 2,
        NeighborCount = 3,
        CenterWeighted = 4,
        Corner = 5,
        CornerWeighted = 6,
        MigrateDistance = 7,
        CenterSparse = 8,
        LeftEighth = 9,
        RadioactiveWalls = 10,
        AgainstAnyWall = 11,
        TouchAnyWall = 12,
        EastWestEighths = 13,
        NearBarrier = 14,
        Pairs = 15,
        LocationSequence = 16,
        Altruism = 17,
        AltruismSacrifice = 18,
        CenterUnweighted = 40,
    };

    static std::optional<Challenge> fromId(unsigned id);
    Id id() const;

    // Records challenge progress and queues any deaths caused by the challenge.
    void recordStep(People &people, const Grid &grid, unsigned simStep,
                    unsigned stepsPerGeneration, RandomUintGenerator &generator) const;

    // Returns whether the individual passes and the score used to rank parents.
    std::pair<bool, float> evaluate(const Individual &individual, const Grid &grid) const;

private:
    explicit Challenge(Id id);
    Id challengeId;
};

} // namespace BS
