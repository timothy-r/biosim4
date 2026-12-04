#include "../include/simulationPresentation.h"
#include "../include/analysis.h"

#include <cstdlib>
#include <iostream>

namespace BS {

SimulationPresentation::~SimulationPresentation() noexcept = default;

void SimulationPresentation::printSensorsActions()
{
    BS::printSensorsActions();
}

void SimulationPresentation::startWorld(const Grid &grid, const People &people)
{
    imageWriter.emplace(grid, people);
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

void SimulationPresentation::saveGenerationVideo(unsigned generation, const std::string &imageDir)
{
    imageWriter->saveGenerationVideo(generation, imageDir);
}

void SimulationPresentation::updateGraphLog(const std::string &command)
{
    [[maybe_unused]] const int status = std::system(command.c_str());
}

void SimulationPresentation::appendEpochLog(unsigned generation, unsigned survivors, unsigned murderCount,
                                             const People &people, const std::string &logDir,
                                             GenomeComparisonMethod comparisonMethod, RandomUintGenerator &generator)
{
    BS::appendEpochLog(generation, survivors, murderCount, people, logDir, comparisonMethod, generator);
}

void SimulationPresentation::displaySampleGenomes(const People &people, unsigned populationSize, unsigned count)
{
    BS::displaySampleGenomes(people, populationSize, count);
}

} // namespace BS
