#pragma once

#include <string>

#include "altruismSettingsChange.h"
#include "epochLogEntry.h"

#include "../../domain/include/sensor.h"

namespace BS {

class Grid;
class People;

class SimulationOutput {
public:
    virtual ~SimulationOutput() noexcept = default;

    virtual void printSensorsActions() = 0;
    virtual void startWorld(const Grid &grid, const People &people) = 0;
    virtual void reportInvalidSensorReading(Sensor sensor, float value) = 0;
    virtual void saveVideoFrame(unsigned simStep, unsigned generation, unsigned displayScale, unsigned agentSize) = 0;
    virtual void publishLiveFrame(unsigned, unsigned, unsigned, unsigned, bool = false) {}
    virtual void recordAltruismSettings(const AltruismSettingsStatus &) {}
    virtual void finishRun(bool = false) {}
    virtual void saveGenerationVideo(unsigned generation, const std::string &imageDir) = 0;
    virtual void updateGraphLog(const std::string &command) = 0;
    // Returns whether the log was opened for the entry.
    virtual bool appendEpochLog(const EpochLogEntry &entry, const std::string &logDir) = 0;
    virtual void displaySampleGenomes(const People &people, unsigned populationSize, unsigned count) = 0;
};

} // namespace BS
