#include "application/include/simulation.h"
#include "application/include/simulationCommands.h"
#include "presentation/include/simulationPresentation.h"
#include "simulationControlSocket.h"

#include <cstdlib>
#include <iostream>
#include <memory>

int main(int argc, char **argv)
{
    try {
        BS::SimulationCommands commands;
        std::unique_ptr<BS::SimulationControlSocket> control;
        if (const char *descriptor = std::getenv("BIOSIM4_CONTROL_FD")) {
            control = std::make_unique<BS::SimulationControlSocket>(descriptor, commands);
        }
        const char *liveFrameDirectory = std::getenv("BIOSIM4_LIVE_FRAME_DIR");
        BS::SimulationPresentation presentation{liveFrameDirectory ? liveFrameDirectory : ""};
        BS::Simulation simulation{presentation, control ? &commands : nullptr};
        simulation.run(argc, argv);
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
