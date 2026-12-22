#include "simulationCommands.h"

#include <algorithm>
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

bool SimulationCommands::completeStep()
{
    const std::lock_guard lock(mutex);
    ready = pending.size();
    return stepResult.has_value() || std::any_of(pending.begin(), pending.end(), [](const Pending &request) {
        return request.command == SimulationCommand::Pause || request.command == SimulationCommand::Stop;
    });
}

bool SimulationCommands::processAtBoundary()
{
    std::unique_lock lock(mutex);
    if (stepResult) {
        stepResult->set_value(CommandResult::Paused);
        stepResult.reset();
    }

    for (;;) {
        // A paused run can accept more commands without processing another step first.
        while (!pending.empty() && (ready > 0 || paused)) {
            auto request = std::move(pending.front());
            pending.pop_front();
            if (ready > 0) {
                --ready;
            }
            if (request.command == SimulationCommand::StepOnce) {
                if (paused) {
                    stepResult.emplace(std::move(request.result));
                    return true;
                }
                request.result.set_value(CommandResult::InvalidState);
                continue;
            }
            if (request.command == SimulationCommand::Stop) {
                stopResult.emplace(std::move(request.result));
                return false;
            }
            paused = request.command == SimulationCommand::Pause;
            request.result.set_value(paused ? CommandResult::Paused : CommandResult::Running);
        }
        if (!paused || closed) {
            return true;
        }
        changed.wait(lock, [this] { return closed || !pending.empty(); });
    }
}

void SimulationCommands::close(CommandResult result)
{
    {
        const std::lock_guard lock(mutex);
        closed = true;
        if (stepResult) {
            stepResult->set_value(result);
            stepResult.reset();
        }
        if (stopResult) {
            stopResult->set_value(result);
            stopResult.reset();
        }
        for (auto &request : pending) {
            request.result.set_value(request.command == SimulationCommand::Stop ? result : CommandResult::Closed);
        }
        pending.clear();
    }
    changed.notify_all();
}

} // namespace BS
