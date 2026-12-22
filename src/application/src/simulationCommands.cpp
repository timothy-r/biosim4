#include "simulationCommands.h"

#include <utility>

namespace BS {

std::future<CommandResult> SimulationCommands::submit(SimulationCommand command)
{
    constexpr std::size_t queueCapacity = 32;
    Pending request{command, {}};
    auto result = request.result.get_future();
    {
        const std::lock_guard lock(mutex);
        if (closed) {
            request.result.set_value(CommandResult::Closed);
        } else if (pending.size() >= queueCapacity) {
            request.result.set_value(CommandResult::QueueFull);
        } else {
            pending.push_back(std::move(request));
        }
    }
    changed.notify_one();
    return result;
}

void SimulationCommands::processAtBoundary()
{
    std::unique_lock lock(mutex);
    for (;;) {
        while (!pending.empty()) {
            auto &request = pending.front();
            paused = request.command == SimulationCommand::Pause;
            request.result.set_value(paused ? CommandResult::Paused : CommandResult::Running);
            pending.pop_front();
        }
        if (!paused || closed) {
            return;
        }
        changed.wait(lock, [this] { return closed || !pending.empty(); });
    }
}

void SimulationCommands::close()
{
    {
        const std::lock_guard lock(mutex);
        closed = true;
        for (auto &request : pending) {
            request.result.set_value(CommandResult::Closed);
        }
        pending.clear();
    }
    changed.notify_all();
}

} // namespace BS
