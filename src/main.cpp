#include "application/include/simulation.h"
#include "presentation/include/simulationPresentation.h"

#include <cstdlib>
#include <iostream>
#include <stdexcept>

int main(int argc, char **argv)
{
    BS::SimulationPresentation presentation;
    BS::Simulation simulation{presentation};
    try {
        simulation.run(argc, argv);
    } catch (const std::invalid_argument &error) {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
