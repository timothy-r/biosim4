#pragma once

#include <optional>

#include "../../application/include/simulationOutput.h"
#include "imageWriter.h"

namespace BS {

class SimulationPresentation final : public SimulationOutput {
public:
    ~SimulationPresentation() noexcept override;

    void printSensorsActions() override;
    void startWorld(const Grid &grid, const People &people, const Params &params) override;
    void reportInvalidSensorReading(Sensor sensor, float value) override;
    void saveVideoFrame(unsigned simStep, unsigned generation) override;
    void saveGenerationVideo(unsigned generation) override;
    void updateGraphLog(const std::string &command) override;
    void appendEpochLog(unsigned generation, unsigned survivors, unsigned murderCount,
                        const People &people, const Params &params, RandomUintGenerator &generator) override;
    void displaySampleGenomes(const People &people, unsigned populationSize, unsigned count) override;

private:
    std::optional<ImageWriter> imageWriter;
};

} // namespace BS
