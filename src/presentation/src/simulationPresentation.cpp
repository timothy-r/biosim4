#include "../include/simulationPresentation.h"
#include "../include/analysis.h"

#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <utility>

namespace BS {

SimulationPresentation::SimulationPresentation(std::filesystem::path liveFrameDirectory)
    : liveFrameDirectory{std::move(liveFrameDirectory)}
{
    if (!this->liveFrameDirectory.empty()) {
        std::error_code error;
        std::filesystem::create_directories(this->liveFrameDirectory, error);
        if (error) {
            throw std::invalid_argument("Could not create live frame directory: " + error.message());
        }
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
    nextLiveFrame = {};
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

void SimulationPresentation::publishLiveFrame(unsigned displayScale, unsigned agentSize)
{
    if (liveFrameDirectory.empty()) {
        return;
    }
    const auto now = std::chrono::steady_clock::now();
    if (now < nextLiveFrame) {
        return;
    }
    nextLiveFrame = now + std::chrono::milliseconds(80);

    try {
        imageWriter->saveLiveFrame(liveFrameDirectory, displayScale, agentSize);
    } catch (const std::exception &error) {
        std::cerr << "Live frame publishing stopped: " << error.what() << '\n';
        liveFrameDirectory.clear();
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
    return BS::appendEpochLog(entry, logDir);
}

void SimulationPresentation::displaySampleGenomes(const People &people, unsigned populationSize, unsigned count)
{
    BS::displaySampleGenomes(people, populationSize, count);
}

} // namespace BS
