#include "../include/neuralNetBuilder.h"
#include "../include/connectionList.h"
#include "../include/neuralNet.h"

#include <cassert>

namespace BS {

NeuralNetBuilder::NeuralNetBuilder(unsigned maxNumberNeurons)
    : maxNumberNeurons{maxNumberNeurons}
{
}

void NeuralNetBuilder::build(const Genome &genome, NeuralNet &neuralNet) const
{
    NodeMap nodes;
    ConnectionList connections(maxNumberNeurons, nodes);
    connections.renumber(genome);
    connections.makeNodeList();
    connections.cullUselessNeurons();

    assert(nodes.size() <= maxNumberNeurons);
    uint16_t nextNumber = 0;
    for (auto &[number, node] : nodes) {
        assert(node.numOutputs != 0);
        node.remappedNumber = nextNumber++;
    }

    // Feed-forward evaluates inputs to neurons before inputs to actions.
    // Within each group, keep the original order of the surviving connections.
    neuralNet.connections.clear();
    for (const auto sinkType : {NEURON, ACTION}) {
        for (auto connection : connections.connections()) {
            if (connection.sinkType != sinkType) {
                continue;
            }
            if (connection.sinkType == NEURON) {
                connection.sinkNum = nodes.at(connection.sinkNum).remappedNumber;
            }
            if (connection.sourceType == NEURON) {
                connection.sourceNum = nodes.at(connection.sourceNum).remappedNumber;
            }
            neuralNet.connections.push_back(connection);
        }
    }

    neuralNet.neurons.clear();
    for (const auto &[number, node] : nodes) {
        neuralNet.neurons.push_back({
            initialNeuronOutput(),
            node.numInputsFromSensorsOrOtherNeurons != 0,
        });
    }
}

} // namespace BS
