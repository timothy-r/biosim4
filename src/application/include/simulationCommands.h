#pragma once

#include <condition_variable>
#include <deque>
#include <future>
#include <mutex>

namespace BS {

enum class SimulationCommand { Pause, Resume };
enum class CommandResult { Paused, Running, QueueFull, Closed };

// One queue per run. Adapters submit commands and the simulation consumes them at step boundaries.
class SimulationCommands {
public:
    std::future<CommandResult> submit(SimulationCommand command);
    void processAtBoundary();
    void close();

private:
    struct Pending {
        SimulationCommand command;
        std::promise<CommandResult> result;
    };

    std::mutex mutex;
    std::condition_variable changed;
    std::deque<Pending> pending;
    bool paused = false;
    bool closed = false;
};

} // namespace BS
