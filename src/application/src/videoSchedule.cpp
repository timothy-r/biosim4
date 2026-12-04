#include "../include/videoSchedule.h"

namespace BS {

void VideoSchedule::recordScheduledChange(unsigned generation)
{
    lastScheduledChange = generation;
}

void VideoSchedule::reset()
{
    lastScheduledChange.reset();
}

bool VideoSchedule::shouldRecord(unsigned generation, const Settings &settings) const
{
    if (!settings.enabled) {
        return false;
    }

    const auto window = settings.window;
    return generation % settings.stride == 0
        || (window > 0
            && (generation <= window
                || (lastScheduledChange && generation >= *lastScheduledChange
                    && generation - *lastScheduledChange <= window)));
}

} // namespace BS
