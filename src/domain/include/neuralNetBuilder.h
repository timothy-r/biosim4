#pragma once

namespace BS {

class Genome;
struct NeuralNet;

class NeuralNetBuilder {
public:
    explicit NeuralNetBuilder(unsigned maxNumberNeurons);

    // Rebuilds the connections and resets all neuron state from the genome.
    void build(const Genome &genome, NeuralNet &neuralNet) const;

private:
    unsigned maxNumberNeurons;
};

} // namespace BS
