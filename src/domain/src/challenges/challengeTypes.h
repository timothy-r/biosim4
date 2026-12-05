#pragma once

#include "../../include/challenge.h"

namespace BS::Challenges {

class CircleChallenge : public Challenge {
public:
    explicit CircleChallenge(Id id = Circle) : Challenge{id} {}

private:
    std::pair<bool, float> evaluateSurvivor(const Individual &individual, const Grid &grid) const override;
};

class RightHalfChallenge final : public Challenge {
public:
    RightHalfChallenge() : Challenge{RightHalf} {}

private:
    std::pair<bool, float> evaluateSurvivor(const Individual &individual, const Grid &grid) const override;
};

class RightQuarterChallenge final : public Challenge {
public:
    RightQuarterChallenge() : Challenge{RightQuarter} {}

private:
    std::pair<bool, float> evaluateSurvivor(const Individual &individual, const Grid &grid) const override;
};

class LeftEighthChallenge final : public Challenge {
public:
    LeftEighthChallenge() : Challenge{LeftEighth} {}

private:
    std::pair<bool, float> evaluateSurvivor(const Individual &individual, const Grid &grid) const override;
};

class CenterWeightedChallenge final : public Challenge {
public:
    CenterWeightedChallenge() : Challenge{CenterWeighted} {}

private:
    std::pair<bool, float> evaluateSurvivor(const Individual &individual, const Grid &grid) const override;
};

class CenterUnweightedChallenge final : public Challenge {
public:
    CenterUnweightedChallenge() : Challenge{CenterUnweighted} {}

private:
    std::pair<bool, float> evaluateSurvivor(const Individual &individual, const Grid &grid) const override;
};

class CornerChallenge final : public Challenge {
public:
    CornerChallenge() : Challenge{Corner} {}

private:
    std::pair<bool, float> evaluateSurvivor(const Individual &individual, const Grid &grid) const override;
};

class CornerWeightedChallenge final : public Challenge {
public:
    CornerWeightedChallenge() : Challenge{CornerWeighted} {}

private:
    std::pair<bool, float> evaluateSurvivor(const Individual &individual, const Grid &grid) const override;
};

class AgainstAnyWallChallenge final : public Challenge {
public:
    AgainstAnyWallChallenge() : Challenge{AgainstAnyWall} {}

private:
    std::pair<bool, float> evaluateSurvivor(const Individual &individual, const Grid &grid) const override;
};

class MigrateDistanceChallenge final : public Challenge {
public:
    MigrateDistanceChallenge() : Challenge{MigrateDistance} {}

private:
    std::pair<bool, float> evaluateSurvivor(const Individual &individual, const Grid &grid) const override;
};

class EastWestEighthsChallenge final : public Challenge {
public:
    EastWestEighthsChallenge() : Challenge{EastWestEighths} {}

private:
    std::pair<bool, float> evaluateSurvivor(const Individual &individual, const Grid &grid) const override;
};

class NearBarrierChallenge final : public Challenge {
public:
    NearBarrierChallenge() : Challenge{NearBarrier} {}

private:
    std::pair<bool, float> evaluateSurvivor(const Individual &individual, const Grid &grid) const override;
};

class NeighborCountChallenge final : public Challenge {
public:
    NeighborCountChallenge() : Challenge{NeighborCount} {}

private:
    std::pair<bool, float> evaluateSurvivor(const Individual &individual, const Grid &grid) const override;
};

class CenterSparseChallenge final : public Challenge {
public:
    CenterSparseChallenge() : Challenge{CenterSparse} {}

private:
    std::pair<bool, float> evaluateSurvivor(const Individual &individual, const Grid &grid) const override;
};

class PairsChallenge final : public Challenge {
public:
    PairsChallenge() : Challenge{Pairs} {}

private:
    std::pair<bool, float> evaluateSurvivor(const Individual &individual, const Grid &grid) const override;
};

class RadioactiveWallsChallenge final : public Challenge {
public:
    RadioactiveWallsChallenge() : Challenge{RadioactiveWalls} {}

    void recordStep(People &people, const Grid &grid, unsigned simStep,
                    unsigned stepsPerGeneration, RandomUintGenerator &generator) const override;

private:
    std::pair<bool, float> evaluateSurvivor(const Individual &individual, const Grid &grid) const override;
};

class TouchAnyWallChallenge final : public Challenge {
public:
    TouchAnyWallChallenge() : Challenge{TouchAnyWall} {}

    void recordStep(People &people, const Grid &grid, unsigned simStep,
                    unsigned stepsPerGeneration, RandomUintGenerator &generator) const override;

private:
    std::pair<bool, float> evaluateSurvivor(const Individual &individual, const Grid &grid) const override;
};

class LocationSequenceChallenge final : public Challenge {
public:
    LocationSequenceChallenge() : Challenge{LocationSequence} {}

    void recordStep(People &people, const Grid &grid, unsigned simStep,
                    unsigned stepsPerGeneration, RandomUintGenerator &generator) const override;

private:
    std::pair<bool, float> evaluateSurvivor(const Individual &individual, const Grid &grid) const override;
};

class AltruismSacrificeChallenge final : public Challenge {
public:
    AltruismSacrificeChallenge() : Challenge{AltruismSacrifice} {}

private:
    std::pair<bool, float> evaluateSurvivor(const Individual &individual, const Grid &grid) const override;
};

class AltruismChallenge final : public CircleChallenge {
public:
    AltruismChallenge() : CircleChallenge{Altruism} {}

private:
    const Challenge *sacrificeRule(unsigned completedGeneration, const AltruismSettings &settings) const override;
    AltruismSacrificeChallenge sacrifice;
};

} // namespace BS::Challenges
