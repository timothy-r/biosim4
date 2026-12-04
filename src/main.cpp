#include "application/include/simulation.h"
#include "presentation/include/simulationPresentation.h"

#include <cstdlib>
#include <iostream>
#include <stdexcept>

int main(int argc, char **argv)
{
    try {
        const char *liveFrameDirectory = std::getenv("BIOSIM4_LIVE_FRAME_DIR");
        BS::SimulationPresentation presentation{liveFrameDirectory ? liveFrameDirectory : ""};
        BS::Simulation simulation{presentation};
        simulation.run(argc, argv);
    } catch (const std::invalid_argument &error) {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
