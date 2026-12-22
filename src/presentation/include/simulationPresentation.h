#pragma once

#include <filesystem>
#include <optional>

#include "../../application/include/simulationOutput.h"
#include "imageWriter.h"
#include "liveFramePublisher.h"

namespace BS {

class SimulationPresentation final : public SimulationOutput {
public:
    explicit SimulationPresentation(std::filesystem::path liveFrameDirectory = {});
    ~SimulationPresentation() noexcept override;

    void printSensorsActions() override;
    void startWorld(const Grid &grid, const People &people) override;
    void reportInvalidSensorReading(Sensor sensor, float value) override;
    void saveVideoFrame(unsigned simStep, unsigned generation, unsigned displayScale, unsigned agentSize) override;
    void publishLiveFrame(unsigned generation, unsigned step, unsigned displayScale, unsigned agentSize,
                          bool force = false) override;
    void finishRun(bool stopped = false) override;
    void recordAltruismSettings(const AltruismSettingsStatus &settings) override;
    void saveGenerationVideo(unsigned generation, const std::string &imageDir) override;
    void updateGraphLog(const std::string &command) override;
    bool appendEpochLog(const EpochLogEntry &entry, const std::string &logDir) override;
    void displaySampleGenomes(const People &people, unsigned populationSize, unsigned count) override;

private:
    std::optional<ImageWriter> imageWriter;
    std::optional<LiveFramePublisher> liveFrames;
};

} // namespace BS
