#pragma once

namespace BS {

struct EpochLogEntry {
    unsigned generation;
    unsigned survivors;
    unsigned murderCount;
    float geneticDiversity;
    float averageGenomeLength;
};

} // namespace BS
