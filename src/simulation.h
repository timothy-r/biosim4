#pragma once

#include <memory>
#include <vector>

#include "imageWriter.h"

namespace BS {

class Genome;
class Individual;

class Simulation {
public:
    void run(int argc, char **argv);

private:
    enum class RunMode { STOP, RUN, PAUSE, ABORT };

    void stepIndividual(Individual &individual, unsigned simStep);
    void endOfStep(unsigned simStep, unsigned generation);
    void endOfGeneration(unsigned generation);

    static void initializeRandomPopulation();
    static void initializeNewGeneration(const std::vector<std::shared_ptr<Genome>> &parentGenomes);
    static unsigned spawnNewGeneration(unsigned generation, unsigned murderCount);

    friend struct SimulationGenerationTestAccess;

    RunMode runMode = RunMode::STOP;
    ImageWriter imageWriter;
};

} // namespace BS
