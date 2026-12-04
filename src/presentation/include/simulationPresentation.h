#pragma once

#include <optional>

#include "../../application/include/simulationOutput.h"
#include "imageWriter.h"

namespace BS {

class SimulationPresentation final : public SimulationOutput {
public:
    ~SimulationPresentation() noexcept override;

    void printSensorsActions() override;
    void startWorld(const Grid &grid, const People &people) override;
    void reportInvalidSensorReading(Sensor sensor, float value) override;
    void saveVideoFrame(unsigned simStep, unsigned generation, unsigned displayScale, unsigned agentSize) override;
    void saveGenerationVideo(unsigned generation, const std::string &imageDir) override;
    void updateGraphLog(const std::string &command) override;
    void appendEpochLog(unsigned generation, unsigned survivors, unsigned murderCount,
                        const People &people, const std::string &logDir,
                        GenomeComparisonMethod comparisonMethod, RandomUintGenerator &generator) override;
    void displaySampleGenomes(const People &people, unsigned populationSize, unsigned count) override;

private:
    std::optional<ImageWriter> imageWriter;
};

} // namespace BS
