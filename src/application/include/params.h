#ifndef PARAMS_H_INCLUDED
#define PARAMS_H_INCLUDED

#include <cstdint>
#include <string>

#include "../../domain/include/genome.h"

namespace BS {

// Simulation settings loaded by ParamManager.
struct Params {
    unsigned population; // >= 0
    unsigned stepsPerGeneration; // > 0
    unsigned maxGenerations; // >= 0
    unsigned numThreads; // > 0
    unsigned signalLayers; // >= 1
    unsigned genomeMaxLength; // > 0
    unsigned maxNumberNeurons; // > 0
    double pointMutationRate; // 0.0..1.0
    double geneInsertionDeletionRate; // 0.0..1.0
    double deletionRatio; // 0.0..1.0
    bool killEnable;
    bool sexualReproduction;
    bool chooseParentsByFitness;
    float populationSensorRadius; // > 0.0
    unsigned signalSensorRadius; // > 0
    float responsiveness; // >= 0.0
    unsigned responsivenessCurveKFactor; // 1, 2, 3, or 4
    unsigned longProbeDistance; // > 0
    unsigned shortProbeBarrierDistance; // > 0
    float valenceSaturationMag;
    bool saveVideo;
    unsigned videoStride; // > 0
    unsigned videoSaveFirstFrames; // >= 0, overrides videoStride
    unsigned displayScale;
    unsigned agentSize;
    unsigned genomeAnalysisStride; // > 0
    unsigned displaySampleGenomes; // >= 0
    GenomeComparisonMethod genomeComparisonMethod;
    bool updateGraphLog;
    unsigned updateGraphLogStride; // > 0
    unsigned challenge;
    unsigned barrierType; // >= 0
    bool deterministic;
    unsigned RNGSeed; // >= 0

    // These must not change after initialization
    uint16_t sizeX; // 2..0x10000
    uint16_t sizeY; // 2..0x10000
    unsigned genomeInitialLengthMin; // > 0 and < genomeInitialLengthMax
    unsigned genomeInitialLengthMax; // > 0 and < genomeInitialLengthMin
    std::string logDir;
    std::string imageDir;
    std::string graphLogUpdateCommand;

    // These are updated automatically and not set via the parameter file
    unsigned parameterChangeGenerationNumber; // the most recent generation number that an automatic parameter change occured at
};

} // end namespace BS

#endif // PARAMS_H_INCLUDED
