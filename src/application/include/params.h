#ifndef PARAMS_H_INCLUDED
#define PARAMS_H_INCLUDED

#include <cstdint>
#include <string>

#include "../../domain/include/altruismSettings.h"
#include "../../domain/include/genome.h"

namespace BS {

// Settings fixed when the simulation initializes its world and workers.
struct StartupSettings {
    uint16_t sizeX;
    uint16_t sizeY;
    unsigned population;
    unsigned signalLayers;
    unsigned numThreads;
    bool deterministic;
    unsigned RNGSeed;
    unsigned genomeInitialLengthMin;
    unsigned genomeInitialLengthMax;
    unsigned genomeMaxLength;

    bool operator==(const StartupSettings &other) const
    {
        return sizeX == other.sizeX
            && sizeY == other.sizeY
            && population == other.population
            && signalLayers == other.signalLayers
            && numThreads == other.numThreads
            && deterministic == other.deterministic
            && RNGSeed == other.RNGSeed
            && genomeInitialLengthMin == other.genomeInitialLengthMin
            && genomeInitialLengthMax == other.genomeInitialLengthMax
            && genomeMaxLength == other.genomeMaxLength;
    }
};

// Simulation settings loaded by ParamManager.
struct Params {
    StartupSettings startup;
    unsigned stepsPerGeneration; // > 0
    unsigned maxGenerations; // >= 0
    unsigned maxNumberNeurons; // > 0
    double pointMutationRate; // 0.0..1.0
    double geneInsertionDeletionRate; // 0.0..1.0
    double deletionRatio; // 0.0..1.0
    bool killEnable;
    bool sexualReproduction;
    bool chooseParentsByFitness;
    float populationSensorRadius; // > 0.0
    unsigned signalSensorRadius; // > 0
    unsigned responsivenessCurveKFactor; // 1, 2, 3, or 4
    unsigned longProbeDistance; // > 0
    unsigned shortProbeBarrierDistance; // > 0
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
    AltruismSettings altruism;
    unsigned barrierType; // >= 0

    std::string logDir;
    std::string imageDir;
    std::string graphLogUpdateCommand;
};

} // end namespace BS

#endif // PARAMS_H_INCLUDED
