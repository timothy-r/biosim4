#pragma once

#include <condition_variable>
#include <deque>
#include <future>
#include <mutex>
#include <optional>
#include <variant>

#include "altruismSettingsChange.h"

namespace BS {

enum class SimulationCommand { Pause, Resume, StepOnce, Stop };
enum class CommandResult { Paused, Running, Finished, Stopped, InvalidState, QueueFull, Closed };

struct SettingsCommandResult {
    enum class Status { Scheduled, Invalid, QueueFull, Closed };
    Status status;
    std::uint64_t revision = 0;
    StepPosition effectiveAt{};
};

// One queue per run. Adapters submit commands and the simulation consumes them at step boundaries.
class SimulationCommands {
public:
    std::future<CommandResult> submit(SimulationCommand command);
    std::future<SettingsCommandResult> submit(AltruismSettingsPatch patch);
    // Take the command cutoff before publishing the completed frame.
    bool completeStep();
    // Returns whether the simulation should continue.
    bool processAtBoundary(AltruismOverrides &altruism, StepPosition nextStep);
    void close(CommandResult result = CommandResult::Closed);

private:
    struct ControlRequest {
        SimulationCommand command;
        std::promise<CommandResult> result;
    };
    struct SettingsRequest {
        AltruismSettingsPatch patch;
        std::promise<SettingsCommandResult> result;
    };

    static constexpr std::size_t queueCapacity = 32;

    std::mutex mutex;
    std::condition_variable changed;
    std::deque<std::variant<ControlRequest, SettingsRequest>> pending;
    std::size_t ready = 0;
    std::optional<std::promise<CommandResult>> stepResult;
    std::optional<std::promise<CommandResult>> stopResult;
    bool paused = false;
    bool closed = false;
};

} // namespace BS
