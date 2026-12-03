#include "../include/individual.h"

#include <catch2/catch_test_macros.hpp>

namespace BS {

    TEST_CASE("Individuals wire the same genome using their own neuron limits", "[Individual]")
    {
        auto genome = std::make_shared<Genome>();
        genome->add(Gene{SENSOR, 0, NEURON, 0, 1});
        genome->add(Gene{SENSOR, 0, NEURON, 1, 1});
        genome->add(Gene{NEURON, 0, ACTION, 0, 1});
        genome->add(Gene{NEURON, 1, ACTION, 0, 1});

        Individual oneNeuron;
        oneNeuron.initialize(1, Coord{}, genome, Dir{}, 4, 1);

        Individual twoNeurons;
        twoNeurons.initialize(2, Coord{}, genome, Dir{}, 4, 2);

        CHECK(oneNeuron.nnet.neurons.size() == 1);
        REQUIRE(oneNeuron.nnet.connections.size() == 4);
        CHECK(oneNeuron.nnet.connections.back().sourceNum == 0);

        CHECK(twoNeurons.nnet.neurons.size() == 2);
        REQUIRE(twoNeurons.nnet.connections.size() == 4);
        CHECK(twoNeurons.nnet.connections.back().sourceNum == 1);
    }

} // namespace BS
