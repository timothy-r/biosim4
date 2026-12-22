#pragma once

#include <condition_variable>
#include <deque>
#include <future>
#include <mutex>
#include <optional>

namespace BS {

enum class SimulationCommand { Pause, Resume, StepOnce };
enum class CommandResult { Paused, Running, Finished, InvalidState, QueueFull, Closed };

// One queue per run. Adapters submit commands and the simulation consumes them at step boundaries.
class SimulationCommands {
public:
    std::future<CommandResult> submit(SimulationCommand command);
    // Take the command cutoff before publishing the completed frame.
    bool completeStep();
    void processAtBoundary();
    void close(bool finished = false);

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
    bool paused = false;
    bool closed = false;
};

} // namespace BS
