#include "application/include/simulation.h"
#include "presentation/include/simulationPresentation.h"

int main(int argc, char **argv)
{
    BS::SimulationPresentation presentation;
    BS::Simulation simulation{presentation};
    simulation.run(argc, argv);

    return 0;
}
