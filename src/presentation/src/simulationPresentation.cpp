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

void SimulationPresentation::startWorld(const Grid &grid, const People &people, const Params &params)
{
    imageWriter.emplace(grid, people, params);
}

void SimulationPresentation::reportInvalidSensorReading(Sensor sensor, float value)
{
    std::cout << "sensorVal=" << static_cast<int>(value) << " for " << sensorName(sensor) << std::endl;
}

void SimulationPresentation::saveVideoFrame(unsigned simStep, unsigned generation)
{
    if (!imageWriter->saveVideoFrameSync(simStep, generation)) {
        std::cout << "imageWriter busy" << std::endl;
    }
}

void SimulationPresentation::saveGenerationVideo(unsigned generation)
{
    imageWriter->saveGenerationVideo(generation);
}

void SimulationPresentation::updateGraphLog(const std::string &command)
{
    [[maybe_unused]] const int status = std::system(command.c_str());
}

void SimulationPresentation::appendEpochLog(unsigned generation, unsigned survivors, unsigned murderCount,
                                             const People &people, const Params &params, RandomUintGenerator &generator)
{
    BS::appendEpochLog(generation, survivors, murderCount, people, params, generator);
}

void SimulationPresentation::displaySampleGenomes(const People &people, unsigned populationSize, unsigned count)
{
    BS::displaySampleGenomes(people, populationSize, count);
}

} // namespace BS
