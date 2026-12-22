#pragma once

namespace BS {

struct AltruismSettings {
    unsigned firstKinGeneration = 12;
    float similarityThreshold = 0.7f;
    unsigned passesPerSacrifice = 10;

    bool operator==(const AltruismSettings &other) const
    {
        return firstKinGeneration == other.firstKinGeneration && similarityThreshold == other.similarityThreshold
            && passesPerSacrifice == other.passesPerSacrifice;
    }
};

} // namespace BS
