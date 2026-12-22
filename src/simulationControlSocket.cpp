#include "simulationControlSocket.h"

#include "application/include/simulationCommands.h"

#include <cerrno>
#include <charconv>
#include <cstring>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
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

bool receiveByte(int socket, char &byte)
{
    ssize_t received;
    do {
        received = recv(socket, &byte, 1, 0);
    } while (received < 0 && errno == EINTR);
    return received == 1;
}

bool sendReply(int socket, std::string_view reply)
{
    while (!reply.empty()) {
        const auto sent = send(socket, reply.data(), reply.size(), sendFlags);
        if (sent < 0 && errno == EINTR) {
            continue;
        }
        if (sent <= 0) {
            return false;
        }
        reply.remove_prefix(static_cast<std::size_t>(sent));
    }
    return true;
}

// The private settings message carries three numbers in field order. -1 leaves a field unchanged.
std::string changeAltruismSettings(int socket, SimulationCommands &commands)
{
    std::string line;
    char byte = '\0';
    while (line.size() < 128 && receiveByte(socket, byte) && byte != '\n') {
        line += byte;
    }
    if (line.size() == 128 || byte != '\n') {
        return {};
    }
    std::istringstream input(line);
    input.imbue(std::locale::classic());
    std::int64_t firstGeneration, passes;
    double threshold;
    if (!(input >> firstGeneration >> threshold >> passes) || !(input >> std::ws).eof()
        || firstGeneration < -1 || firstGeneration > std::numeric_limits<unsigned>::max()
        || passes < -1 || passes > std::numeric_limits<unsigned>::max()
        || (threshold < 0.0 && threshold != -1.0)) {
        return "V";
    }
    AltruismSettingsPatch patch;
    if (firstGeneration != -1) patch.firstKinGeneration = static_cast<unsigned>(firstGeneration);
    if (threshold != -1.0) patch.similarityThreshold = threshold;
    if (passes != -1) patch.passesPerSacrifice = static_cast<unsigned>(passes);
    const auto result = commands.submit(patch).get();
    switch (result.status) {
    case SettingsCommandResult::Status::Scheduled:
        return "A" + std::to_string(result.revision) + ' ' + std::to_string(result.effectiveAt.generation)
            + ' ' + std::to_string(result.effectiveAt.step) + '\n';
    case SettingsCommandResult::Status::Invalid: return "V";
    case SettingsCommandResult::Status::QueueFull: return "B";
    case SettingsCommandResult::Status::Closed: return "C";
    }
    return "E";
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
        if (!receiveByte(socket, request)) {
            break;
        }

        std::string reply = "E";
        if (request == 'P' || request == 'R') {
            const auto command = request == 'P' ? SimulationCommand::Pause : SimulationCommand::Resume;
            reply = response(commands.submit(command).get());
        } else if (request == 'S') {
            reply = response(commands.submit(SimulationCommand::StepOnce).get());
        } else if (request == 'T') {
            reply = response(commands.submit(SimulationCommand::Stop).get());
        } else if (request == 'A') {
            reply = changeAltruismSettings(socket, commands);
        }
        if (reply.empty() || !sendReply(socket, reply)) {
            break;
        }
    }
    commands.close();
}

} // namespace BS
