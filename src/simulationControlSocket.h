#pragma once

#include <thread>

namespace BS {

class SimulationCommands;

// Reads one-byte commands from a private Unix socket inherited from the supervisor.
class SimulationControlSocket {
public:
    SimulationControlSocket(const char *descriptor, SimulationCommands &commands);
    ~SimulationControlSocket();

private:
    void serve();

    SimulationCommands &commands;
    int socket = -1;
    std::thread worker;
};

} // namespace BS
