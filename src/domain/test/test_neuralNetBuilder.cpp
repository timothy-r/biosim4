#include "../include/neuralNetBuilder.h"
#include "../include/genome.h"
#include "../include/neuralNet.h"

#include <catch2/catch_test_macros.hpp>

namespace BS {

TEST_CASE("Builder remaps both endpoints of recurrent connections and preserves connection order",
          "[Domain][NeuralNetBuilder][NeuralWiring]")
{
    Genome genome;
    genome.add(Gene{SENSOR, RANDOM, ACTION, MOVE_Y, 1000});
    genome.add(Gene{NEURON, 6, NEURON, 3, 2000});
    genome.add(Gene{NEURON, 6, ACTION, MOVE_X, 3000});
    genome.add(Gene{NEURON, 3, NEURON, 6, 4000});
    genome.add(Gene{NEURON, 6, NEURON, 6, 5000});
    genome.add(Gene{SENSOR, LOC_X, NEURON, 6, 6000});

    NeuralNet neuralNet;
    NeuralNetBuilder{8}.build(genome, neuralNet);

    const std::vector<Gene> expectedConnections{
        {NEURON, 1, NEURON, 0, 2000},
        {NEURON, 0, NEURON, 1, 4000},
        {NEURON, 1, NEURON, 1, 5000},
        {SENSOR, LOC_X, NEURON, 1, 6000},
        {SENSOR, RANDOM, ACTION, MOVE_Y, 1000},
        {NEURON, 1, ACTION, MOVE_X, 3000},
    };
    CHECK(neuralNet.connections == expectedConnections);
    REQUIRE(neuralNet.neurons.size() == 2);
    for (const auto &neuron : neuralNet.neurons) {
        CHECK(neuron.driven);
        CHECK(neuron.output == 0.5f);
    }
}

TEST_CASE("Builder prunes dead-end chains and isolated self-loops while keeping direct actions",
          "[Domain][NeuralNetBuilder][NeuralWiring]")
{
    Genome genome;
    genome.add(Gene{SENSOR, LOC_X, NEURON, 1, 8192});
    genome.add(Gene{NEURON, 1, NEURON, 4, 8192});
    genome.add(Gene{NEURON, 4, NEURON, 7, 8192});
    genome.add(Gene{NEURON, 2, NEURON, 2, 8192});
    genome.add(Gene{SENSOR, LOC_Y, NEURON, 2, 8192});
    genome.add(Gene{SENSOR, RANDOM, ACTION, MOVE_Y, 4096});

    NeuralNet neuralNet;
    NeuralNetBuilder{8}.build(genome, neuralNet);

    const std::vector<Gene> expectedConnections{{SENSOR, RANDOM, ACTION, MOVE_Y, 4096}};
    CHECK(neuralNet.connections == expectedConnections);
    CHECK(neuralNet.neurons.empty());
}

TEST_CASE("Builder combines neuron IDs that alias under the configured limit",
          "[Domain][NeuralNetBuilder][NeuralWiring]")
{
    Genome genome;
    genome.add(Gene{SENSOR, LOC_X, NEURON, 2, 4096});
    genome.add(Gene{SENSOR, LOC_Y, NEURON, 6, 8192});
    genome.add(Gene{NEURON, 2, ACTION, MOVE_X, 4096});
    genome.add(Gene{NEURON, 6, ACTION, MOVE_Y, 8192});

    NeuralNet neuralNet;
    NeuralNetBuilder{4}.build(genome, neuralNet);

    const std::vector<Gene> expectedConnections{
        {SENSOR, LOC_X, NEURON, 0, 4096},
        {SENSOR, LOC_Y, NEURON, 0, 8192},
        {NEURON, 0, ACTION, MOVE_X, 4096},
        {NEURON, 0, ACTION, MOVE_Y, 8192},
    };
    CHECK(neuralNet.connections == expectedConnections);
    REQUIRE(neuralNet.neurons.size() == 1);
    CHECK(neuralNet.neurons.front().driven);
}

TEST_CASE("Rebuilding a neural net replaces its wiring and resets its outputs",
          "[Domain][NeuralNetBuilder][NeuralWiring]")
{
    const NeuralNetBuilder builder{8};
    NeuralNet neuralNet;
    Genome original;
    original.add(Gene{SENSOR, LOC_X, NEURON, 6, 8192});
    original.add(Gene{NEURON, 6, ACTION, MOVE_X, 8192});
    builder.build(original, neuralNet);
    REQUIRE(neuralNet.connections.size() == 2);
    REQUIRE(neuralNet.neurons.size() == 1);
    REQUIRE(neuralNet.neurons[0].driven);
    neuralNet.neurons[0].output = -0.75f;

    Genome replacement;
    replacement.add(Gene{NEURON, 3, NEURON, 3, 2048});
    replacement.add(Gene{NEURON, 3, ACTION, MOVE_Y, 4096});
    builder.build(replacement, neuralNet);

    const std::vector<Gene> expectedConnections{
        {NEURON, 0, NEURON, 0, 2048},
        {NEURON, 0, ACTION, MOVE_Y, 4096},
    };
    CHECK(neuralNet.connections == expectedConnections);
    REQUIRE(neuralNet.neurons.size() == 1);
    CHECK_FALSE(neuralNet.neurons[0].driven);
    CHECK(neuralNet.neurons[0].output == 0.5f);

    builder.build(Genome{}, neuralNet);
    CHECK(neuralNet.connections.empty());
    CHECK(neuralNet.neurons.empty());
}

} // namespace BS
