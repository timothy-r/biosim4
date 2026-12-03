#include "../include/neuralNet.h"
#include <cmath>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

namespace BS {

    TEST_CASE("TestCreate","[NeuralNet]") {
        
        unsigned size = 10;
        NeuralNet nnet;

        nnet.neurons.clear();

        for (unsigned neuronNum = 0; neuronNum < size; ++neuronNum) {
            nnet.neurons.push_back( {} );
            nnet.neurons.back().output = 0.5;
            nnet.neurons.back().driven = true;
        } 

        CHECK(nnet.neurons.size() == size);
    }

    TEST_CASE("Feed-forward reads each direct sensor connection in order", "[NeuralNet]")
    {
        NeuralNet network;
        network.connections = {
            {SENSOR, LOC_X, ACTION, MOVE_X, 8192},
            {SENSOR, LOC_Y, ACTION, MOVE_X, -8192},
            {SENSOR, LOC_X, ACTION, MOVE_X, 8192},
        };
        std::vector<Sensor> reads;
        const auto actions = network.feedForward([&reads](Sensor sensor) {
            reads.push_back(sensor);
            return 0.25f * reads.size();
        });

        const std::vector<Sensor> expectedReads{LOC_X, LOC_Y, LOC_X};
        CHECK(reads == expectedReads);
        CHECK(actions[MOVE_X] == 0.5f);
        CHECK(actions[MOVE_Y] == 0.0f);
    }

    TEST_CASE("Feed-forward activates an internal neuron before computing actions", "[NeuralNet]")
    {
        NeuralNet network;
        network.neurons = {{0.5f, true}};
        network.connections = {
            {SENSOR, LOC_X, NEURON, 0, 8192},
            {NEURON, 0, ACTION, MOVE_X, 8192},
        };

        const auto actions = network.feedForward([](Sensor) { return 0.25f; });

        CHECK(actions[MOVE_X] == Catch::Approx(std::tanh(0.25f)));
    }

    TEST_CASE("Feed-forward retains recurrent neuron output between steps", "[NeuralNet]")
    {
        NeuralNet network;
        network.neurons = {{0.5f, true}};
        network.connections = {
            {NEURON, 0, NEURON, 0, 8192},
            {NEURON, 0, ACTION, MOVE_X, 8192},
        };
        const auto readSensor = [](Sensor) { return 0.0f; };

        const auto first = network.feedForward(readSensor);
        const auto second = network.feedForward(readSensor);

        const float firstOutput = std::tanh(0.5f);
        CHECK(first[MOVE_X] == Catch::Approx(firstOutput));
        CHECK(second[MOVE_X] == Catch::Approx(std::tanh(firstOutput)));
    }

} // namespace BS
