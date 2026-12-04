#include "../include/individualSensorContext.h"
#include "../../common/include/grid.h"

#include <cassert>
#include <cmath>

namespace BS {

float IndividualSensorContext::getPopulationDensity(Coord loc) const
{
    const auto neighborhood = grid.countNeighborhood(loc, populationSensorRadius);
    return static_cast<float>(neighborhood.occupied) / neighborhood.cells;
}

float IndividualSensorContext::getShortProbeBarrierSensorValue(Coord loc, Dir dir) const
{
    const auto range = shortProbeBarrierDistance;
    const auto forward = grid.longProbeBarrierFwd(loc, dir, range);
    const auto reverse = grid.longProbeBarrierFwd(loc, dir.rotate180Deg(), range);
    const float shiftedDistance = forward + (range - reverse);
    return (shiftedDistance / 2.0) / range;
}

float IndividualSensorContext::getPopulationDensityAlongAxis(Coord loc, Dir dir) const
{
    // Converts the population along the specified axis to the sensor range. The
    // locations of neighbors are scaled by the inverse of their distance times
    // the positive absolute cosine of the difference of their angle and the
    // specified axis. The maximum positive or negative magnitude of the sum is
    // about 2*radius. We don't adjust for being close to a border, so populations
    // along borders and in corners are commonly sparser than away from borders.
    // An empty neighborhood results in a sensor value exactly midrange; below
    // midrange if the population density is greatest in the reverse direction,
    // above midrange if density is greatest in forward direction.

    assert(dir != Compass::CENTER);  // require a defined axis

    double sum = 0.0;
    Coord dirVec = dir.asNormalizedCoord();
    double len = std::sqrt(dirVec.x * dirVec.x + dirVec.y * dirVec.y);
    double dirVecX = dirVec.x / len;
    double dirVecY = dirVec.y / len; // Unit vector components along dir

    auto f = [&](Coord tloc) {
        if (tloc != loc && grid.isOccupiedAt(tloc)) {
            Coord offset = tloc - loc;
            double proj = dirVecX * offset.x + dirVecY * offset.y; // Magnitude of projection along dir
            double contrib = proj / (offset.x * offset.x + offset.y * offset.y);
            sum += contrib;
        }
    };

    grid.visitNeighborhood(loc, populationSensorRadius, f);

    double maxSumMag = 6.0 * populationSensorRadius;
    assert(sum >= -maxSumMag && sum <= maxSumMag);

    double sensorVal;
    sensorVal = sum / maxSumMag; // convert to -1.0..1.0
    sensorVal = (sensorVal + 1.0) / 2.0; // convert to 0.0..1.0

    return sensorVal;
}

float IndividualSensorContext::getSignalDensity(unsigned layerNum, Coord loc) const
{
    // returns magnitude of the specified signal layer in a neighborhood, with
    // 0.0..maxSignalSum converted to the sensor range.

    unsigned countLocs = 0;
    unsigned long sum = 0;
    Coord center = loc;

    auto f = [&](Coord tloc) {
        ++countLocs;
        sum += signalMagnitude(layerNum, tloc);
    };

    grid.visitNeighborhood(center, signalSensorRadius, f);
    double maxSum = (float)countLocs * maxSignalMagnitude;
    double sensorVal = sum / maxSum; // convert to 0.0..1.0

    return sensorVal;
}

float IndividualSensorContext::getSignalDensityAlongAxis(unsigned layerNum, Coord loc, Dir dir) const
{
    // Converts the signal density along the specified axis to sensor range. The
    // values of cell signal levels are scaled by the inverse of their distance times
    // the positive absolute cosine of the difference of their angle and the
    // specified axis. The maximum positive or negative magnitude of the sum is
    // about 2*radius*maxSignalMagnitude (?). We don't adjust for being close to a border,
    // so signal densities along borders and in corners are commonly sparser than
    // away from borders.

    assert(dir != Compass::CENTER); // require a defined axis

    double sum = 0.0;
    Coord dirVec = dir.asNormalizedCoord();
    double len = std::sqrt(dirVec.x * dirVec.x + dirVec.y * dirVec.y);
    double dirVecX = dirVec.x / len;
    double dirVecY = dirVec.y / len; // Unit vector components along dir

    auto f = [&](Coord tloc) {
        if (tloc != loc) {
            Coord offset = tloc - loc;
            double proj = (dirVecX * offset.x + dirVecY * offset.y); // Magnitude of projection along dir
            double contrib = (proj * signalMagnitude(layerNum, tloc)) /
                    (offset.x * offset.x + offset.y * offset.y);
            sum += contrib;
        }
    };

    grid.visitNeighborhood(loc, signalSensorRadius, f);

    double maxSumMag = 6.0 * signalSensorRadius * maxSignalMagnitude;
    assert(sum >= -maxSumMag && sum <= maxSumMag);
    double sensorVal = sum / maxSumMag; // convert to -1.0..1.0
    sensorVal = (sensorVal + 1.0) / 2.0; // convert to 0.0..1.0

    return sensorVal;
}

} // namespace BS
