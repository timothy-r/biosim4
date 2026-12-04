#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace BS {

struct ImageWriter;

class LiveFramePublisher {
public:
    explicit LiveFramePublisher(std::filesystem::path directory);

    void start();
    void publish(ImageWriter &writer, unsigned generation, unsigned step, unsigned displayScale, unsigned agentSize);
    void finish();

private:
    struct Frame {
        std::uint64_t sequence;
        unsigned generation;
        unsigned step;
    };

    std::string frameName(std::uint64_t sequence) const;
    void writeStatus(bool finished) const;
    void disable(const char *error);

    std::filesystem::path directory;
    std::string runId;
    std::optional<Frame> frame;
    std::chrono::steady_clock::time_point nextFrame{};
    bool enabled = false;
};

} // namespace BS
