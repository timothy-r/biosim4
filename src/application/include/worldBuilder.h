#pragma once

#include <memory>
#include <vector>

namespace BS {

class Genome;
class Grid;
class People;
class Signals;
struct RandomUintGenerator;

class WorldBuilder {
public:
    struct Settings {
        unsigned barrierType;
        unsigned genomeInitialLengthMin;
        unsigned genomeInitialLengthMax;
        unsigned genomeMaxLength;
        double pointMutationRate;
        double geneInsertionDeletionRate;
        double deletionRatio;
        bool sexualReproduction;
        bool chooseParentsByFitness;
        unsigned longProbeDistance;
        unsigned maxNumberNeurons;
    };

    WorldBuilder(Grid &grid, Signals &signals, People &people);

    // Rebuilds the allocated world. An empty parent list creates random genomes.
    void buildPopulation(const Settings &settings, RandomUintGenerator &generator,
                         const std::vector<std::shared_ptr<Genome>> &parentGenomes);

private:
    Grid &grid;
    Signals &signals;
    People &people;
};

} // namespace BS
