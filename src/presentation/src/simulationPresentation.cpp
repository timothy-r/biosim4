#include "../include/simulationPresentation.h"
#include "../include/analysis.h"

#include <cstdlib>
#include <iostream>
#include <utility>

namespace BS {

SimulationPresentation::SimulationPresentation(std::filesystem::path liveFrameDirectory)
{
    if (!liveFrameDirectory.empty()) {
        liveFrames.emplace(std::move(liveFrameDirectory));
    }
}

SimulationPresentation::~SimulationPresentation() noexcept = default;

void SimulationPresentation::printSensorsActions()
{
    BS::printSensorsActions();
}

void SimulationPresentation::startWorld(const Grid &grid, const People &people)
{
    imageWriter.emplace(grid, people);
    if (liveFrames) {
        liveFrames->start();
    }
}

void SimulationPresentation::reportInvalidSensorReading(Sensor sensor, float value)
{
    std::cout << "sensorVal=" << static_cast<int>(value) << " for " << sensorName(sensor) << std::endl;
}

void SimulationPresentation::saveVideoFrame(unsigned, unsigned, unsigned displayScale, unsigned agentSize)
{
    if (!imageWriter->saveVideoFrameSync(displayScale, agentSize)) {
        std::cout << "imageWriter busy" << std::endl;
    }
}

void SimulationPresentation::publishLiveFrame(unsigned generation, unsigned step,
                                              unsigned displayScale, unsigned agentSize, bool force)
{
    if (liveFrames) {
        liveFrames->publish(*imageWriter, generation, step, displayScale, agentSize, force);
    }
}

void SimulationPresentation::recordAltruismSettings(const AltruismSettingsStatus &settings)
{
    if (liveFrames) {
        liveFrames->recordAltruismSettings(settings);
    }
}

void SimulationPresentation::finishRun(bool stopped)
{
    if (liveFrames) {
        liveFrames->finish(stopped);
    }
}

void SimulationPresentation::saveGenerationVideo(unsigned generation, const std::string &imageDir)
{
    imageWriter->saveGenerationVideo(generation, imageDir);
}

void SimulationPresentation::updateGraphLog(const std::string &command)
{
    [[maybe_unused]] const int status = std::system(command.c_str());
}

bool SimulationPresentation::appendEpochLog(const EpochLogEntry &entry, const std::string &logDir)
{
    if (liveFrames) {
        liveFrames->recordGeneration(entry);
    }
    return BS::appendEpochLog(entry, logDir);
}

void SimulationPresentation::displaySampleGenomes(const People &people, unsigned populationSize, unsigned count)
{
    BS::displaySampleGenomes(people, populationSize, count);
}

} // namespace BS
