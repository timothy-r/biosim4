#pragma once

#include "../../domain/include/altruismSettings.h"

#include <cstdint>
#include <limits>
#include <optional>

namespace BS {

struct StepPosition {
    unsigned generation;
    unsigned step;
};

struct AltruismSettingsPatch {
    std::optional<unsigned> firstKinGeneration;
    std::optional<double> similarityThreshold;
    std::optional<unsigned> passesPerSacrifice;

    bool valid() const
    {
        return (firstKinGeneration || similarityThreshold || passesPerSacrifice)
            && (!firstKinGeneration || *firstKinGeneration > 0)
            && (!similarityThreshold || (*similarityThreshold >= 0.0 && *similarityThreshold <= 1.0))
            && (!passesPerSacrifice || (*passesPerSacrifice > 0
                && *passesPerSacrifice <= std::numeric_limits<std::uint16_t>::max()));
    }

    AltruismSettings overlay(const AltruismSettings &base) const
    {
        return {
            firstKinGeneration.value_or(base.firstKinGeneration),
            static_cast<float>(similarityThreshold.value_or(base.similarityThreshold)),
            passesPerSacrifice.value_or(base.passesPerSacrifice),
        };
    }
};

struct AltruismOverrides {
    AltruismSettingsPatch values;
    std::uint64_t revision = 0;

    void apply(const AltruismSettingsPatch &patch)
    {
        if (patch.firstKinGeneration) values.firstKinGeneration = patch.firstKinGeneration;
        if (patch.similarityThreshold) values.similarityThreshold = patch.similarityThreshold;
        if (patch.passesPerSacrifice) values.passesPerSacrifice = patch.passesPerSacrifice;
        ++revision;
    }
};

struct AltruismSettingsStatus {
    AltruismSettings values;
    std::uint64_t revision;
    StepPosition effectiveAt;
};

} // namespace BS
