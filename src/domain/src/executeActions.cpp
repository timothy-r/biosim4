// executeActions.cpp -- Executes the actions computed for a single simStep for a specified individual

#include "../include/executeActions.h"
#include "../include/individual.h"
#include "../include/people.h"
#include "../include/signals.h"
#include "../../common/include/dirFactory.h"
#include "../../common/include/grid.h"
#include "../../common/include/random.h"

#include <cassert>
#include <cmath>

namespace BS {

namespace {

// Given a factor in the range 0.0..1.0, return a bool with the
// probability of it being true proportional to factor. For example, if
// factor == 0.2, then there is a 20% chance this function will
// return true.
bool prob2bool(float factor, RandomUintGenerator &generator)
{
    assert(factor >= 0.0 && factor <= 1.0);
    return (generator() / (float)RANDOM_UINT_MAX) < factor;
}


// This takes a probability from 0.0..1.0 and adjusts it according to an
// exponential curve. The steepness of the curve is determined by the K factor
// which is a small positive integer. This tends to reduce the activity level
// a bit (makes the people less reactive and jittery).
float responseCurve(float r, float k)
{
    return std::pow((r - 2.0), -2.0 * k) - std::pow(2.0, -2.0 * k) * (1.0 - r);
}


} // namespace

/**********************************************************************************
Action levels are driven by sensors or internal neurons as connected by an agent's
neural net brain. Each agent's neural net is reevaluated once each simulator
step (simStep). After evaluating the action neuron outputs, this function is
called to execute the actions according to their output levels. This function is
called in multi-threaded mode and operates on a single individual while other
threads are doing to the same to other individuals.

Action (their output) values arrive here as floating point values of arbitrary
range (because they are the raw sums of zero or more weighted inputs) and will
eventually be converted in this function to a probability 0.0..1.0 of actually
getting executed.

For the various possible action neurons, if they are driven by a sufficiently
strong level, we do this:

    MOVE_* actions- queue our agent for deferred movement with people.queueForMove(); the
         queue will be executed at the end of the multithreaded loop in a single thread.
    SET_RESPONSIVENESS action - immediately change indiv.responsiveness to the action
         level scaled to 0.0..1.0 (because we have exclusive access to this member in
         our own individual during this function)
    SET_OSCILLATOR_PERIOD action - immediately change our individual's indiv.oscPeriod
         to the action level exponentially scaled to 2..2048 (TBD)
    EMIT_SIGNALn action(s) - immediately increment the signal level at our agent's
         location using signals.increment() (using a thread-safe call)
    KILL_FORWARD action - queue the other agent for deferred death with
         people.queueForDeath()

The deferred movement and death queues will be emptied by the caller at the end of the
simulation step in a single thread after all individuals have been
evaluated multithreadedly.
**********************************************************************************/

void executeActions(Individual &indiv, const std::array<float, Action::NUM_ACTIONS> &actionLevels,
                    const Grid &grid, People &people, Signals &signals, RandomUintGenerator &generator,
                    unsigned responsivenessCurveKFactor, bool killEnabled)
{
    // Only a subset of all possible actions might be enabled (i.e., compiled in).
    // This returns true if the specified action is enabled. See domain/include/action.h
    // for how to enable sensors and actions during compilation.
    auto isEnabled = [](enum Action action){ return (int)action < (int)Action::NUM_ACTIONS; };

    indiv.applyInternalActions(actionLevels);

    // The remaining actions use responsiveness adjusted by the response curve.
    float responsivenessAdjusted = responseCurve(indiv.responsiveness, responsivenessCurveKFactor);

    // Emit signal0 - if this action value is below a threshold, nothing emitted.
    // Otherwise convert the action value to a probability of emitting one unit of
    // signal (pheromone).
    // Pheromones may be emitted immediately (see signals.cpp). If this action neuron
    // is enabled but not driven, nothing will be emitted.
    if (isEnabled(Action::EMIT_SIGNAL0)) {
        constexpr float emitThreshold = 0.5;  // 0.0..1.0; 0.5 is midlevel
        float level = actionLevels[Action::EMIT_SIGNAL0];
        level = (std::tanh(level) + 1.0) / 2.0; // convert to 0.0..1.0
        level *= responsivenessAdjusted;
        if (level > emitThreshold && prob2bool(level, generator)) {
            signals.increment(0, indiv.loc);
        }
    }

    // Kill forward -- if this action value is > threshold, value is converted to probability
    // of an attempted murder. Probabilities under the threshold are considered 0.0.
    // If this action neuron is enabled but not driven, the neighbors are safe.
    if (isEnabled(Action::KILL_FORWARD) && killEnabled) {
        constexpr float killThreshold = 0.5;  // 0.0..1.0; 0.5 is midlevel
        float level = actionLevels[Action::KILL_FORWARD];
        level = (std::tanh(level) + 1.0) / 2.0; // convert to 0.0..1.0
        level *= responsivenessAdjusted;
        if (level > killThreshold && prob2bool((level - ACTION_MIN) / ACTION_RANGE, generator)) {
            Coord otherLoc = indiv.loc + indiv.lastMoveDir;
            if (grid.isInBounds(otherLoc) && grid.isOccupiedAt(otherLoc)) {
                Individual &indiv2 = people.getIndividual(otherLoc);
                assert((indiv.loc - indiv2.loc).length() == 1);
                people.queueForDeath(indiv2);
            }
        }
    }

    // ------------- Movement action neurons ---------------

    // There are multiple action neurons for movement. Each type of movement neuron
    // urges the individual to move in some specific direction. We sum up all the
    // X and Y components of all the movement urges, then pass the X and Y sums through
    // a transfer function (tanh()) to get a range -1.0..1.0. The absolute values of the
    // X and Y values are passed through prob2bool() to convert to -1, 0, or 1, then
    // multiplied by the component's signum. This results in the x and y components of
    // a normalized movement offset. I.e., the probability of movement in either
    // dimension is the absolute value of tanh of the action level X,Y components and
    // the direction is the sign of the X, Y components. For example, for a particular
    // action neuron:
    //     X, Y == -5.9, +0.3 as raw action levels received here
    //     X, Y == -0.999, +0.29 after passing raw values through tanh()
    //     Xprob, Yprob == 99.9%, 29% probability of X and Y becoming 1 (or -1)
    //     X, Y == -1, 0 after applying the sign and probability
    //     The agent will then be moved West (an offset of -1, 0) if it's a legal move.

    float level;
    Coord offset;
    Coord lastMoveOffset = indiv.lastMoveDir.asNormalizedCoord();

    // moveX,moveY will be the accumulators that will hold the sum of all the
    // urges to move along each axis. (+- floating values of arbitrary range)
    float moveX = isEnabled(Action::MOVE_X) ? actionLevels[Action::MOVE_X] : 0.0;
    float moveY = isEnabled(Action::MOVE_Y) ? actionLevels[Action::MOVE_Y] : 0.0;

    if (isEnabled(Action::MOVE_EAST)) moveX += actionLevels[Action::MOVE_EAST];
    if (isEnabled(Action::MOVE_WEST)) moveX -= actionLevels[Action::MOVE_WEST];
    if (isEnabled(Action::MOVE_NORTH)) moveY += actionLevels[Action::MOVE_NORTH];
    if (isEnabled(Action::MOVE_SOUTH)) moveY -= actionLevels[Action::MOVE_SOUTH];

    if (isEnabled(Action::MOVE_FORWARD)) {
        level = actionLevels[Action::MOVE_FORWARD];
        moveX += lastMoveOffset.x * level;
        moveY += lastMoveOffset.y * level;
    }
    if (isEnabled(Action::MOVE_REVERSE)) {
        level = actionLevels[Action::MOVE_REVERSE];
        moveX -= lastMoveOffset.x * level;
        moveY -= lastMoveOffset.y * level;
    }
    if (isEnabled(Action::MOVE_LEFT)) {
        level = actionLevels[Action::MOVE_LEFT];
        offset = indiv.lastMoveDir.rotate90DegCCW().asNormalizedCoord();
        moveX += offset.x * level;
        moveY += offset.y * level;
    }
    if (isEnabled(Action::MOVE_RIGHT)) {
        level = actionLevels[Action::MOVE_RIGHT];
        offset = indiv.lastMoveDir.rotate90DegCW().asNormalizedCoord();
        moveX += offset.x * level;
        moveY += offset.y * level;
    }
    if (isEnabled(Action::MOVE_RL)) {
        level = actionLevels[Action::MOVE_RL];
        offset = indiv.lastMoveDir.rotate90DegCW().asNormalizedCoord();
        moveX += offset.x * level;
        moveY += offset.y * level;
    }

    if (isEnabled(Action::MOVE_RANDOM)) {
        level = actionLevels[Action::MOVE_RANDOM];
        offset = DirFactory::random8(generator).asNormalizedCoord();
        moveX += offset.x * level;
        moveY += offset.y * level;
    }

    // Convert the accumulated X, Y sums to the range -1.0..1.0 and scale by the
    // individual's responsiveness (0.0..1.0) (adjusted by a curve)
    moveX = std::tanh(moveX);
    moveY = std::tanh(moveY);
    moveX *= responsivenessAdjusted;
    moveY *= responsivenessAdjusted;

    // The probability of movement along each axis is the absolute value
    int16_t probX = (int16_t)prob2bool(std::abs(moveX), generator); // convert abs(level) to 0 or 1
    int16_t probY = (int16_t)prob2bool(std::abs(moveY), generator); // convert abs(level) to 0 or 1

    // The direction of movement (if any) along each axis is the sign
    int16_t signumX = moveX < 0.0 ? -1 : 1;
    int16_t signumY = moveY < 0.0 ? -1 : 1;

    // Generate a normalized movement offset, where each component is -1, 0, or 1
    Coord movementOffset = { (int16_t)(probX * signumX), (int16_t)(probY * signumY) };

    // Move there if it's a valid location
    Coord newLoc = indiv.loc + movementOffset;
    if (grid.isInBounds(newLoc) && grid.isEmptyAt(newLoc)) {
        people.queueForMove(indiv, newLoc);
    }
}

} // end namespace BS

