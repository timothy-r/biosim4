#include "../include/signals.h"
#include "../../common/include/grid.h"

#include <algorithm>

namespace BS {

Signals::Signals(const Grid &grid) : grid{grid}
{
}

void Signals::init(uint16_t numLayers)
{
    data = std::vector<Layer>(numLayers, Layer(grid.sizeX(), grid.sizeY()));
}

Layer &Signals::operator[](uint16_t layerNum)
{
    return data[layerNum];
}

const Layer &Signals::operator[](uint16_t layerNum) const
{
    return data[layerNum];
}

uint8_t Signals::getMagnitude(uint16_t layerNum, Coord loc) const
{
    return (*this)[layerNum][loc.x][loc.y];
}

void Signals::increment(uint16_t layerNum, Coord loc)
{
    constexpr float radius = 1.5f;
    constexpr unsigned centerIncreaseAmount = 2;
    constexpr unsigned neighborIncreaseAmount = 1;

#pragma omp critical
    {
        Layer &layer = data[layerNum];
        grid.visitNeighborhood(loc, radius, [&layer](Coord neighbor) {
            auto &magnitude = layer[neighbor.x][neighbor.y];
            if (magnitude < SIGNAL_MAX) {
                magnitude = std::min(SIGNAL_MAX, magnitude + neighborIncreaseAmount);
            }
        });

        // The neighborhood includes the center, which receives an additional increase.
        auto &center = layer[loc.x][loc.y];
        if (center < SIGNAL_MAX) {
            center = std::min(SIGNAL_MAX, center + centerIncreaseAmount);
        }
    }
}

void Signals::zeroFill()
{
    for (Layer &layer : data) {
        layer.zeroFill();
    }
}

void Signals::fade(unsigned layerNum)
{
    Layer &layer = data[layerNum];
    for (uint16_t x = 0; x < layer.size(); ++x) {
        Column &column = layer[x];
        for (uint16_t y = 0; y < column.size(); ++y) {
            if (column[y] > SIGNAL_MIN) {
                --column[y];
            }
        }
    }
}

} // namespace BS
