#include <cassert>
#include <climits>
#include <cmath>

#include "../include/individual.h"
#include "../include/individualSensorContext.h"
#include "../../common/include/grid.h"

namespace BS {

    // This is called when any individual is spawned.
    // The responsiveness parameter will be initialized here to maximum value
    // of 1.0, then depending on which action activation function is used,
    // the default undriven value may be changed to 1.0 or action midrange.
    void Individual::initialize(uint16_t index_, Coord loc_, std::shared_ptr<Genome> genome_, Dir lastMove, unsigned dist,
                           unsigned maxNumberNeurons)
    {
        index = index_;
        loc = loc_;
        //birthLoc = loc_;

        age = 0;
        oscPeriod = 34; // ToDo !!! define a constant
        alive = true;
        lastMoveDir = lastMove;
        responsiveness = 0.5; // range 0.0..1.0
        longProbeDist = dist;
        challengeBits = (unsigned)false; // will be set true when some task gets accomplished

        genome = genome_;

        createWiringFromGenome(maxNumberNeurons);
    }

    // This function is used when an agent is spawned. This function converts the
    // agent's inherited genome into the agent's neural net brain. There is a close
    // correspondence between the genome and the neural net, but a connection
    // specified in the genome will not be represented in the neural net if the
    // connection feeds a neuron that does not itself feed anything else.
    // Neurons get renumbered in the process:
    // 1. Create a set of referenced neuron numbers where each index is in the
    //    range 0..maxNumberNeurons - 1, keeping a count of outputs for each neuron.
    // 2. Delete any referenced neuron index that has no outputs or only feeds itself.
    // 3. Renumber the remaining neurons sequentially starting at 0.
    void Individual::createWiringFromGenome(unsigned maxNumberNeurons)
    {
        NodeMap nodeMap;  // list of neurons and their number of inputs and outputs
        ConnectionList connectionList(maxNumberNeurons, nodeMap); // synaptic connections

        // Convert the indiv's genome to a renumbered connection list
        connectionList.renumber(genome);

        // Make a node (neuron) list from the renumbered connection list
        connectionList.makeNodeList();

        // Find and remove neurons that don't feed anything or only feed themself.
        // This reiteratively removes all connections to the useless neurons.
        connectionList.cullUselessNeurons();

        // The neurons map now has all the referenced neurons, their neuron numbers, and
        // the number of outputs for each neuron. Now we'll renumber the neurons
        // starting at zero.

        assert(nodeMap.size() <= maxNumberNeurons);

        uint16_t newNumber = 0;
        for (auto & node : nodeMap) {
            assert(node.second.numOutputs != 0);
            node.second.remappedNumber = newNumber++;
        }

        // Create the indiv's connection list in two passes:
        // First the connections to neurons, then the connections to actions.
        // Feed-forward evaluation relies on this ordering.

        nnet.connections.clear();

        // First, the connections from sensor or neuron to a neuron
        for (auto const &conn : connectionList.connections()) {
            if (conn.sinkType == NEURON) {
                nnet.connections.push_back(conn);
                auto &newConn = nnet.connections.back();
                // fix the destination neuron number
                newConn.sinkNum = nodeMap[newConn.sinkNum].remappedNumber;
                // if the source is a neuron, fix its number too
                if (newConn.sourceType == NEURON) {
                    newConn.sourceNum = nodeMap[newConn.sourceNum].remappedNumber;
                }
            }
        }

        // Last, the connections from sensor or neuron to an action
        for (auto const &conn : connectionList.connections()) {
            if (conn.sinkType == ACTION) {
                nnet.connections.push_back(conn);
                auto &newConn = nnet.connections.back();
                // if the source is a neuron, fix its number
                if (newConn.sourceType == NEURON) {
                    newConn.sourceNum = nodeMap[newConn.sourceNum].remappedNumber;
                }
            }
        }

        // Create the indiv's neural node list
        nnet.neurons.clear();

        // Iterate in the same order used to assign the compact neuron numbers.
        for (const auto &entry : nodeMap) {
            nnet.neurons.push_back({
                initialNeuronOutput(),
                entry.second.numInputsFromSensorsOrOtherNeurons != 0,
            });
        }
    }


    float Individual::distanceMoved() const
    {
        return (loc - birthLoc).length();
    }

    std::array<float, Action::NUM_ACTIONS> Individual::feedForward(
        unsigned simStep, const IndividualSensorContext &context)
    {
        return nnet.feedForward([this, simStep, &context](Sensor sensor) {
            return getSensor(sensor, simStep, context);
        });
    }

    void Individual::applyInternalActions(const std::array<float, Action::NUM_ACTIONS> &actionLevels)
    {
        const auto normalized = [&actionLevels](Action action) -> float {
            return (std::tanh(actionLevels[action]) + 1.0) / 2.0;
        };

        if constexpr (Action::SET_RESPONSIVENESS < Action::NUM_ACTIONS) {
            responsiveness = normalized(Action::SET_RESPONSIVENESS);
        }

        if constexpr (Action::SET_OSCILLATOR_PERIOD < Action::NUM_ACTIONS) {
            const unsigned period = 1 + static_cast<int>(
                1.5 + std::exp(7.0 * normalized(Action::SET_OSCILLATOR_PERIOD)));
            assert(period >= 2 && period <= 2048);
            oscPeriod = period;
        }

        if constexpr (Action::SET_LONGPROBE_DIST < Action::NUM_ACTIONS) {
            constexpr unsigned maxLongProbeDistance = 32;
            const float distance = 1 + normalized(Action::SET_LONGPROBE_DIST) * maxLongProbeDistance;
            longProbeDist = static_cast<unsigned>(distance);
        }
    }

    // Returned sensor values range SENSOR_MIN..SENSOR_MAX
    float Individual::getSensor(Sensor sensorNum, unsigned simStep,
                                const IndividualSensorContext &context) const
    {
        float sensorVal = 0.0;

        switch (sensorNum) {
        case Sensor::AGE:
            // Converts age (units of simSteps compared to life expectancy)
            // linearly to normalized sensor range 0.0..1.0
            sensorVal = (float)age / context.stepsPerGeneration;
            break;
        case Sensor::BOUNDARY_DIST:
        {
            // Finds closest boundary, compares that to the max possible dist
            // to a boundary from the center, and converts that linearly to the
            // sensor range 0.0..1.0
            int distX = std::min<int>(loc.x, (context.grid.sizeX() - loc.x) - 1);
            int distY = std::min<int>(loc.y, (context.grid.sizeY() - loc.y) - 1);
            int closest = std::min<int>(distX, distY);
            int maxPossible = std::max<int>(context.grid.sizeX() / 2 - 1, context.grid.sizeY() / 2 - 1);
            sensorVal = (float)closest / maxPossible;
            break;
        }
        case Sensor::BOUNDARY_DIST_X:
        {
            // Measures the distance to nearest boundary in the east-west axis,
            // max distance is half the grid width; scaled to sensor range 0.0..1.0.
            int minDistX = std::min<int>(loc.x, (context.grid.sizeX() - loc.x) - 1);
            sensorVal = minDistX / (context.grid.sizeX() / 2.0);
            break;
        }
        case Sensor::BOUNDARY_DIST_Y:
        {
            // Measures the distance to nearest boundary in the south-north axis,
            // max distance is half the grid height; scaled to sensor range 0.0..1.0.
            int minDistY = std::min<int>(loc.y, (context.grid.sizeY() - loc.y) - 1);
            sensorVal = minDistY / (context.grid.sizeY() / 2.0);
            break;
        }
        case Sensor::LAST_MOVE_DIR_X:
        {
            // X component -1,0,1 maps to sensor values 0.0, 0.5, 1.0
            auto lastX = lastMoveDir.asNormalizedCoord().x;
            sensorVal = lastX == 0 ? 0.5 :
                    (lastX == -1 ? 0.0 : 1.0);
            break;
        }
        case Sensor::LAST_MOVE_DIR_Y:
        {
            // Y component -1,0,1 maps to sensor values 0.0, 0.5, 1.0
            auto lastY = lastMoveDir.asNormalizedCoord().y;
            sensorVal = lastY == 0 ? 0.5 :
                    (lastY == -1 ? 0.0 : 1.0);
            break;
        }
        case Sensor::LOC_X:
            // Maps current X location 0..context.grid.sizeX()-1 to sensor range 0.0..1.0
            sensorVal = (float)loc.x / (context.grid.sizeX() - 1);
            break;
        case Sensor::LOC_Y:
            // Maps current Y location 0..context.grid.sizeY()-1 to sensor range 0.0..1.0
            sensorVal = (float)loc.y / (context.grid.sizeY() - 1);
            break;
        case Sensor::OSC1:
        {
            // Maps the oscillator sine wave to sensor range 0.0..1.0;
            // cycles starts at simStep 0 for everbody.
            float phase = (simStep % oscPeriod) / (float)oscPeriod; // 0.0..1.0
            float factor = -std::cos(phase * 2.0f * 3.1415927f);
            assert(factor >= -1.0f && factor <= 1.0f);
            factor += 1.0f;    // convert to 0.0..2.0
            factor /= 2.0;     // convert to 0.0..1.0
            sensorVal = factor;
            // Clip any round-off error
            sensorVal = std::min<float>(1.0, std::max<float>(0.0, sensorVal));
            break;
        }
        case Sensor::LONGPROBE_POP_FWD:
        {
            // Measures the distance to the nearest other individual in the
            // forward direction. If non found, returns the maximum sensor value.
            // Maps the result to the sensor range 0.0..1.0.
            sensorVal = context.grid.longProbePopulationFwd(loc, lastMoveDir, longProbeDist) / (float)longProbeDist; // 0..1
            break;
        }
        case Sensor::LONGPROBE_BAR_FWD:
        {
            // Measures the distance to the nearest barrier in the forward
            // direction. If non found, returns the maximum sensor value.
            // Maps the result to the sensor range 0.0..1.0.
            sensorVal = context.grid.longProbeBarrierFwd(loc, lastMoveDir, longProbeDist) / (float)longProbeDist; // 0..1
            break;
        }
        case Sensor::POPULATION:
        {
            // Returns population density in neighborhood converted linearly from
            // 0..100% to sensor range
            unsigned countLocs = 0;
            unsigned countOccupied = 0;
            Coord center = loc;

            auto f = [&](Coord tloc) {
                ++countLocs;
                if (context.grid.isOccupiedAt(tloc)) {
                    ++countOccupied;
                }
            };

            context.grid.visitNeighborhood(center, context.populationSensorRadius, f);
            sensorVal = (float)countOccupied / countLocs;
            break;
        }
        case Sensor::POPULATION_FWD:
            // Sense population density along axis of last movement direction, mapped
            // to sensor range 0.0..1.0
            sensorVal = context.getPopulationDensityAlongAxis(loc, lastMoveDir);
            break;
        case Sensor::POPULATION_LR:
            // Sense population density along an axis 90 degrees from last movement direction
            sensorVal = context.getPopulationDensityAlongAxis(loc, lastMoveDir.rotate90DegCW());
            break;
        case Sensor::BARRIER_FWD:
            // Sense the nearest barrier along axis of last movement direction, mapped
            // to sensor range 0.0..1.0
            sensorVal = context.grid.getShortProbeBarrierDistance(loc, lastMoveDir, context.shortProbeBarrierDistance);
            break;
        case Sensor::BARRIER_LR:
            // Sense the nearest barrier along axis perpendicular to last movement direction, mapped
            // to sensor range 0.0..1.0
            sensorVal = context.grid.getShortProbeBarrierDistance(loc, lastMoveDir.rotate90DegCW(), context.shortProbeBarrierDistance);
            break;
        case Sensor::RANDOM:
            // Returns a random sensor value in the range 0.0..1.0.
            sensorVal = context.randomValue() / (float)UINT_MAX;
            break;
        case Sensor::SIGNAL0:
            // Returns magnitude of signal0 in the local neighborhood, with
            // 0.0..maxSignalSum converted to sensorRange 0.0..1.0
            sensorVal = context.getSignalDensity(0, loc);
            break;
        case Sensor::SIGNAL0_FWD:
            // Sense signal0 density along axis of last movement direction
            sensorVal = context.getSignalDensityAlongAxis(0, loc, lastMoveDir);
            break;
        case Sensor::SIGNAL0_LR:
            // Sense signal0 density along an axis perpendicular to last movement direction
            sensorVal = context.getSignalDensityAlongAxis(0, loc, lastMoveDir.rotate90DegCW());
            break;
        case Sensor::GENETIC_SIM_FWD:
        {
            // Return minimum sensor value if nobody is alive in the forward adjacent location,
            // else returns a similarity match in the sensor range 0.0..1.0
            Coord loc2 = loc + lastMoveDir;
            sensorVal = context.genomeSimilarityAt(genome, loc2);
            break;
        }
        default:
            assert(false);
            break;
        }

        if (std::isnan(sensorVal) || sensorVal < -0.01 || sensorVal > 1.01) {
            context.reportInvalidReading(sensorNum, sensorVal);
            sensorVal = std::max(0.0f, std::min(sensorVal, 1.0f)); // clip
        }

        assert(!std::isnan(sensorVal) && sensorVal >= -0.01 && sensorVal <= 1.01);

        return sensorVal;
    }

} // end namespace BS
