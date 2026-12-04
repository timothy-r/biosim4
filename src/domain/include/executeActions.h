#pragma once

#include <array>

#include "action.h"

namespace BS {

class Grid;
class Individual;
class People;
class Signals;
struct RandomUintGenerator;

void executeActions(Individual &individual, const std::array<float, Action::NUM_ACTIONS> &actionLevels,
                    const Grid &grid, People &people, Signals &signals, RandomUintGenerator &generator,
                    unsigned responsivenessCurveKFactor, bool killEnabled);

} // namespace BS
