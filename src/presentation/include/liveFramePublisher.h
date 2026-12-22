#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

#include "../../application/include/epochLogEntry.h"
#include "../../application/include/altruismSettingsChange.h"

namespace BS {

struct ImageWriter;

class LiveFramePublisher {
public:
    explicit LiveFramePublisher(std::filesystem::path directory);

    void start();
    void publish(ImageWriter &writer, unsigned generation, unsigned step, unsigned displayScale, unsigned agentSize,
                 bool force);
    void recordGeneration(const EpochLogEntry &entry);
    void recordAltruismSettings(const AltruismSettingsStatus &settings);
    void finish(bool stopped);

private:
    struct Frame {
        std::uint64_t sequence;
        unsigned generation;
        unsigned step;
    };

    std::string frameName(std::uint64_t sequence) const;
    void writeStatus(const char *state) const;
    void disable(const char *error);

    std::filesystem::path directory;
    std::string runId;
    std::optional<Frame> frame;
    std::optional<EpochLogEntry> generationStats;
    std::optional<AltruismSettingsStatus> altruismSettings;
    std::chrono::steady_clock::time_point nextFrame{};
    bool enabled = false;
};

} // namespace BS
