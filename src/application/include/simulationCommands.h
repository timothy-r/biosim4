#pragma once

#include <condition_variable>
#include <deque>
#include <future>
#include <mutex>
#include <optional>

namespace BS {

enum class SimulationCommand { Pause, Resume, StepOnce, Stop };
enum class CommandResult { Paused, Running, Finished, Stopped, InvalidState, QueueFull, Closed };

// One queue per run. Adapters submit commands and the simulation consumes them at step boundaries.
class SimulationCommands {
public:
    std::future<CommandResult> submit(SimulationCommand command);
    // Take the command cutoff before publishing the completed frame.
    bool completeStep();
    // Returns whether the simulation should continue.
    bool processAtBoundary();
    void close(CommandResult result = CommandResult::Closed);

private:
    struct Pending {
        SimulationCommand command;
        std::promise<CommandResult> result;
    };

    std::mutex mutex;
    std::condition_variable changed;
    std::deque<Pending> pending;
    std::size_t ready = 0;
    std::optional<std::promise<CommandResult>> stepResult;
    std::optional<std::promise<CommandResult>> stopResult;
    bool paused = false;
    bool closed = false;
};

} // namespace BS
