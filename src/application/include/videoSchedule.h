#pragma once

#include <optional>

namespace BS {

class VideoSchedule {
public:
    struct Settings {
        bool enabled;
        unsigned stride; // Positive, as validated by the configuration reader.
        unsigned window;
    };

    void recordScheduledChange(unsigned generation);
    void reset();
    bool shouldRecord(unsigned generation, const Settings &settings) const;

private:
    std::optional<unsigned> lastScheduledChange;
};

} // namespace BS
