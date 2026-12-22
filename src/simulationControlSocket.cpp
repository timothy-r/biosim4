#include "simulationControlSocket.h"

#include "application/include/simulationCommands.h"

#include <cerrno>
#include <charconv>
#include <cstring>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

namespace BS {
namespace {

constexpr int sendFlags =
#ifdef MSG_NOSIGNAL
    MSG_NOSIGNAL;
#else
    0;
#endif

char response(CommandResult result)
{
    switch (result) {
    case CommandResult::Paused: return 'P';
    case CommandResult::Running: return 'R';
    case CommandResult::Finished: return 'F';
    case CommandResult::Stopped: return 'T';
    case CommandResult::InvalidState: return 'I';
    case CommandResult::QueueFull: return 'B';
    case CommandResult::Closed: return 'C';
    }
    return 'E';
}

} // namespace

SimulationControlSocket::SimulationControlSocket(const char *descriptor, SimulationCommands &commands)
    : commands{commands}
{
    const auto *end = descriptor + std::strlen(descriptor);
    const auto parsed = std::from_chars(descriptor, end, socket);
    if (parsed.ec != std::errc{} || parsed.ptr != end || socket < 0) {
        throw std::invalid_argument("Invalid BIOSIM4_CONTROL_FD");
    }
    int type = 0;
    socklen_t size = sizeof(type);
    if (getsockopt(socket, SOL_SOCKET, SO_TYPE, &type, &size) != 0 || type != SOCK_STREAM) {
        throw std::invalid_argument("BIOSIM4_CONTROL_FD must refer to a stream socket");
    }
#ifdef SO_NOSIGPIPE
    const int enabled = 1;
    if (setsockopt(socket, SOL_SOCKET, SO_NOSIGPIPE, &enabled, sizeof(enabled)) != 0) {
        throw std::runtime_error("Could not configure the BioSim control socket");
    }
#endif
    worker = std::thread(&SimulationControlSocket::serve, this);
}

SimulationControlSocket::~SimulationControlSocket()
{
    commands.close();
    // Wake a blocked read while allowing a completion reply already in flight.
    shutdown(socket, SHUT_RD);
    worker.join();
    close(socket);
}

void SimulationControlSocket::serve()
{
    for (;;) {
        char request;
        ssize_t received;
        do {
            received = recv(socket, &request, 1, 0);
        } while (received < 0 && errno == EINTR);
        if (received != 1) {
            break;
        }

        char reply = 'E';
        if (request == 'P' || request == 'R') {
            const auto command = request == 'P' ? SimulationCommand::Pause : SimulationCommand::Resume;
            reply = response(commands.submit(command).get());
        } else if (request == 'S') {
            reply = response(commands.submit(SimulationCommand::StepOnce).get());
        } else if (request == 'T') {
            reply = response(commands.submit(SimulationCommand::Stop).get());
        }
        ssize_t sent;
        do {
            sent = send(socket, &reply, 1, sendFlags);
        } while (sent < 0 && errno == EINTR);
        if (sent != 1) {
            break;
        }
    }
    commands.close();
}

} // namespace BS
