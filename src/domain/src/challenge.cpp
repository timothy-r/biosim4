#include "../include/challenge.h"
#include "../include/individual.h"
#include "challenges/challengeTypes.h"

#include <algorithm>
#include <iterator>

namespace BS {
namespace {

template<class Type>
std::unique_ptr<Challenge> makeChallenge()
{
    return std::make_unique<Type>();
}

struct ChallengeFactory {
    Challenge::Id id;
    std::unique_ptr<Challenge> (*create)();
};

constexpr ChallengeFactory factories[] = {
    {Challenge::Circle, makeChallenge<Challenges::CircleChallenge>},
    {Challenge::RightHalf, makeChallenge<Challenges::RightHalfChallenge>},
    {Challenge::RightQuarter, makeChallenge<Challenges::RightQuarterChallenge>},
    {Challenge::NeighborCount, makeChallenge<Challenges::NeighborCountChallenge>},
    {Challenge::CenterWeighted, makeChallenge<Challenges::CenterWeightedChallenge>},
    {Challenge::Corner, makeChallenge<Challenges::CornerChallenge>},
    {Challenge::CornerWeighted, makeChallenge<Challenges::CornerWeightedChallenge>},
    {Challenge::MigrateDistance, makeChallenge<Challenges::MigrateDistanceChallenge>},
    {Challenge::CenterSparse, makeChallenge<Challenges::CenterSparseChallenge>},
    {Challenge::LeftEighth, makeChallenge<Challenges::LeftEighthChallenge>},
    {Challenge::RadioactiveWalls, makeChallenge<Challenges::RadioactiveWallsChallenge>},
    {Challenge::AgainstAnyWall, makeChallenge<Challenges::AgainstAnyWallChallenge>},
    {Challenge::TouchAnyWall, makeChallenge<Challenges::TouchAnyWallChallenge>},
    {Challenge::EastWestEighths, makeChallenge<Challenges::EastWestEighthsChallenge>},
    {Challenge::NearBarrier, makeChallenge<Challenges::NearBarrierChallenge>},
    {Challenge::Pairs, makeChallenge<Challenges::PairsChallenge>},
    {Challenge::LocationSequence, makeChallenge<Challenges::LocationSequenceChallenge>},
    {Challenge::Altruism, makeChallenge<Challenges::AltruismChallenge>},
    {Challenge::AltruismSacrifice, makeChallenge<Challenges::AltruismSacrificeChallenge>},
    {Challenge::CenterUnweighted, makeChallenge<Challenges::CenterUnweightedChallenge>},
};

const ChallengeFactory *findFactory(unsigned id)
{
    const auto end = std::end(factories);
    const auto entry = std::find_if(std::begin(factories), end, [id](const ChallengeFactory &factory) {
        return factory.id == id;
    });
    return entry == end ? nullptr : entry;
}

} // namespace

Challenge::Challenge(Id id) : challengeId{id}
{
}

bool Challenge::supports(unsigned id)
{
    return findFactory(id) != nullptr;
}

std::unique_ptr<Challenge> Challenge::fromId(unsigned id)
{
    const auto *factory = findFactory(id);
    return factory ? factory->create() : nullptr;
}

Challenge::Id Challenge::id() const
{
    return challengeId;
}

void Challenge::recordStep(People &, const Grid &, unsigned, unsigned, RandomUintGenerator &) const
{
}

std::pair<bool, float> Challenge::evaluate(const Individual &individual, const Grid &grid) const
{
    return individual.alive ? evaluateSurvivor(individual, grid) : std::pair<bool, float>{false, 0.0f};
}

const Challenge *Challenge::sacrificeRule(unsigned, const AltruismSettings &) const
{
    return nullptr;
}

} // namespace BS
