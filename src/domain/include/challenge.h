#pragma once

#include <memory>
#include <utility>

namespace BS {

class Grid;
class Individual;
class People;
struct AltruismSettings;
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

    virtual ~Challenge() = default;

    static bool supports(unsigned id);
    static std::unique_ptr<Challenge> fromId(unsigned id);
    Id id() const;

    // Records challenge progress and queues any deaths caused by the challenge.
    virtual void recordStep(People &people, const Grid &grid, unsigned simStep,
                            unsigned stepsPerGeneration, RandomUintGenerator &generator) const;

    // Returns whether the individual passes and the score used to rank parents.
    std::pair<bool, float> evaluate(const Individual &individual, const Grid &grid) const;

    // A challenge can supply a secondary rule for matching sacrifices to eligible parents.
    virtual const Challenge *sacrificeRule(unsigned completedGeneration, const AltruismSettings &settings) const;

protected:
    explicit Challenge(Id id);
    virtual std::pair<bool, float> evaluateSurvivor(const Individual &individual, const Grid &grid) const = 0;

private:
    Id challengeId;
};

} // namespace BS
