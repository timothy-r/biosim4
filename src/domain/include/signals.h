#ifndef SIGNALS_H_INCLUDED
#define SIGNALS_H_INCLUDED

#include <cstdint>
#include <vector>

#include "../../common/include/coord.h"
#include "../../common/include/layer.h"

namespace BS {

class Grid;

constexpr unsigned SIGNAL_MIN = 0;
constexpr unsigned SIGNAL_MAX = UINT8_MAX;

class Signals {
public:
    explicit Signals(const Grid &grid);
    void init(uint16_t numLayers);
    Layer &operator[](uint16_t layerNum);
    const Layer &operator[](uint16_t layerNum) const;
    uint8_t getMagnitude(uint16_t layerNum, Coord loc) const;
    void increment(uint16_t layerNum, Coord loc);
    void zeroFill();
    void fade(unsigned layerNum);

private:
    const Grid &grid;
    std::vector<Layer> data;
};

} // namespace BS

#endif // SIGNALS_H_INCLUDED
