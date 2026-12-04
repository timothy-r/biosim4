#pragma once

#include <memory>

#include "../../common/include/coord.h"
#include "../../common/include/dir.h"
#include "../../sensors-actions.h"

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
    unsigned (*signalMagnitude)(unsigned layer, Coord);
    float (*genomeSimilarityAt)(const std::shared_ptr<Genome> &, Coord);
    unsigned (*randomValue)();
    void (*reportInvalidReading)(Sensor, float);
    float getPopulationDensityAlongAxis(Coord loc, Dir dir) const;
    float getSignalDensity(unsigned layerNum, Coord loc) const;
    float getSignalDensityAlongAxis(unsigned layerNum, Coord loc, Dir dir) const;
};

} // namespace BS
