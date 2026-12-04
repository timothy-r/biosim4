#ifndef INDIVIDUAL_H_INCLUDED
#define INDIVIDUAL_H_INCLUDED

// Individual is the structure that represents one individual agent.
#include <memory>
#include <algorithm>
#include <cstdint>
#include <array>

#include "../../common/include/coord.h"
#include "../../common/include/dir.h"
#include "./genome.h"
#include "./connectionList.h"

#include "./neuralNet.h"

namespace BS {

// Also see class People.

constexpr float initialNeuronOutput() { return 0.5; }

struct IndividualSensorContext;

class Individual {

    public:

        bool alive;
        uint16_t index; // index into people[] container
        Coord loc;   // refers to a location in grid[][]

        unsigned age;

        // keep a reference to the genome? use a smart ptr to avoid copying
        std::shared_ptr<Genome> genome;
        NeuralNet nnet;   // derived from .genome

        float responsiveness;  // 0.0..1.0 (0 is like asleep)
        unsigned oscPeriod; // oscillator period in simulation steps
        unsigned longProbeDist; // distance for long forward probe for obstructions
        Dir lastMoveDir;  // direction of last movement
        unsigned challengeBits; // modified when the indiv accomplishes some task


        void initialize(uint16_t index, Coord loc, std::shared_ptr<Genome> genome, Dir lastMove, unsigned dist, unsigned maxNumberNeurons);

        std::array<float, Action::NUM_ACTIONS> feedForward(unsigned simStep, const IndividualSensorContext &context); // reads sensors, returns actions

        void applyInternalActions(const std::array<float, Action::NUM_ACTIONS> &actionLevels);

        float distanceMoved()const;

        // void printNeuralNet() const;

        // move to a presentation class
        void printIGraphEdgeList() const;
        // move to a presentation class
        void printGenome() const;

    private:

        float getSensor(Sensor sensorNum, unsigned simStep, const IndividualSensorContext &context) const;
        void createWiringFromGenome(unsigned maxNumberNeurons);
        Coord birthLoc;
};

} // end namespace BS

#endif // INDIVIDUAL_H_INCLUDED
