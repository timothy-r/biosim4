#include "simulationCommands.h"

#include <algorithm>
#include <utility>

namespace BS {

std::future<CommandResult> SimulationCommands::submit(SimulationCommand command)
{
    ControlRequest request{command, {}};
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

std::future<SettingsCommandResult> SimulationCommands::submit(AltruismSettingsPatch patch)
{
    using Status = SettingsCommandResult::Status;
    SettingsRequest request{std::move(patch), {}};
    auto result = request.result.get_future();
    {
        const std::lock_guard lock(mutex);
        if (closed) {
            request.result.set_value({Status::Closed});
        } else if (!request.patch.valid()) {
            request.result.set_value({Status::Invalid});
        } else if (pending.size() >= queueCapacity) {
            request.result.set_value({Status::QueueFull});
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
    return stepResult.has_value() || std::any_of(pending.begin(), pending.end(), [](const auto &request) {
        const auto *control = std::get_if<ControlRequest>(&request);
        return control && (control->command == SimulationCommand::Pause || control->command == SimulationCommand::Stop);
    });
}

bool SimulationCommands::processAtBoundary(AltruismOverrides &altruism, StepPosition nextStep)
{
    std::unique_lock lock(mutex);
    if (stepResult) {
        stepResult->set_value(CommandResult::Paused);
        stepResult.reset();
    }

    for (;;) {
        // A paused run can accept more commands without processing another step first.
        while (!pending.empty() && (ready > 0 || paused)) {
            auto next = std::move(pending.front());
            pending.pop_front();
            if (ready > 0) {
                --ready;
            }
            if (auto *settings = std::get_if<SettingsRequest>(&next)) {
                altruism.apply(settings->patch);
                settings->result.set_value({SettingsCommandResult::Status::Scheduled, altruism.revision, nextStep});
                continue;
            }
            auto &request = std::get<ControlRequest>(next);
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
            if (auto *control = std::get_if<ControlRequest>(&request)) {
                control->result.set_value(control->command == SimulationCommand::Stop ? result : CommandResult::Closed);
            } else {
                std::get<SettingsRequest>(request).result.set_value({SettingsCommandResult::Status::Closed});
            }
        }
        pending.clear();
    }
    changed.notify_all();
}

} // namespace BS
