#pragma once

#include <string>

#include "../../domain/include/sensor.h"

namespace BS {

class Grid;
class People;
enum class GenomeComparisonMethod : unsigned;
struct RandomUintGenerator;

class SimulationOutput {
public:
    virtual ~SimulationOutput() noexcept = default;

    virtual void printSensorsActions() = 0;
    virtual void startWorld(const Grid &grid, const People &people) = 0;
    virtual void reportInvalidSensorReading(Sensor sensor, float value) = 0;
    virtual void saveVideoFrame(unsigned simStep, unsigned generation, unsigned displayScale, unsigned agentSize) = 0;
    virtual void saveGenerationVideo(unsigned generation, const std::string &imageDir) = 0;
    virtual void updateGraphLog(const std::string &command) = 0;
    virtual void appendEpochLog(unsigned generation, unsigned survivors, unsigned murderCount,
                                const People &people, const std::string &logDir,
                                GenomeComparisonMethod comparisonMethod, RandomUintGenerator &generator) = 0;
    virtual void displaySampleGenomes(const People &people, unsigned populationSize, unsigned count) = 0;
};

} // namespace BS
