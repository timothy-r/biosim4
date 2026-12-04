#pragma once

#include <functional>
#include <memory>

#include "../../common/include/coord.h"
#include "../../common/include/dir.h"
#include "sensor.h"

namespace BS {

class Genome;
class Grid;

struct IndividualSensorContext {
    Grid &grid;
    unsigned stepsPerGeneration;
    float populationSensorRadius;
    float signalSensorRadius;
    unsigned shortProbeBarrierDistance;
    unsigned maxSignalMagnitude;
    std::function<unsigned(unsigned layer, Coord)> signalMagnitude;
    std::function<float(const std::shared_ptr<Genome> &, Coord)> genomeSimilarityAt;
    std::function<unsigned()> randomValue;
    std::function<void(Sensor, float)> reportInvalidReading;
    float getPopulationDensity(Coord loc) const;
    float getPopulationDensityAlongAxis(Coord loc, Dir dir) const;
    float getShortProbeBarrierSensorValue(Coord loc, Dir dir) const;
    float getSignalDensity(unsigned layerNum, Coord loc) const;
    float getSignalDensityAlongAxis(unsigned layerNum, Coord loc, Dir dir) const;
};

} // namespace BS
