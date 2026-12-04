#ifndef SIMULATOR_H_INCLUDED
#define SIMULATOR_H_INCLUDED

// Main header for the simulator. Also see simulator.cpp.

#include "common/include/coord.h"
// #include "common/basicTypes.h"   // types Dir, Coord, Polar and their values
#include "params.h"       // params from the config file plus some extra stuff
#include "domain/include/individual.h"        // data structure for an individual
#include "common/include/grid.h"         // the 2D world where the people live
#include "domain/include/signals.h"      // a 2D array of pheromones that overlay the world grid
#include "domain/include/people.h"        // the 2D world where the people live
#include "common/include/random.h"

namespace BS {

// Some of the survival challenges to try. Some are interesting, some
// not so much. Fine-tune the challenges by tweaking the corresponding code
// in survival-criteria.cpp.
constexpr unsigned CHALLENGE_CIRCLE = 0;
constexpr unsigned CHALLENGE_RIGHT_HALF = 1;
constexpr unsigned CHALLENGE_RIGHT_QUARTER = 2;
constexpr unsigned CHALLENGE_STRING = 3;
constexpr unsigned CHALLENGE_CENTER_WEIGHTED = 4;
constexpr unsigned CHALLENGE_CENTER_UNWEIGHTED = 40;
constexpr unsigned CHALLENGE_CORNER = 5;
constexpr unsigned CHALLENGE_CORNER_WEIGHTED = 6;
constexpr unsigned CHALLENGE_MIGRATE_DISTANCE = 7;
constexpr unsigned CHALLENGE_CENTER_SPARSE = 8;
constexpr unsigned CHALLENGE_LEFT_EIGHTH = 9;
constexpr unsigned CHALLENGE_RADIOACTIVE_WALLS = 10;
constexpr unsigned CHALLENGE_AGAINST_ANY_WALL = 11;
constexpr unsigned CHALLENGE_TOUCH_ANY_WALL = 12;
constexpr unsigned CHALLENGE_EAST_WEST_EIGHTHS = 13;
constexpr unsigned CHALLENGE_NEAR_BARRIER = 14;
constexpr unsigned CHALLENGE_PAIRS = 15;
constexpr unsigned CHALLENGE_LOCATION_SEQUENCE = 16;
constexpr unsigned CHALLENGE_ALTRUISM = 17;
constexpr unsigned CHALLENGE_ALTRUISM_SACRIFICE = 18;

extern ParamManager paramManager; // manages simulator params from the config file plus more
extern const Params &p; // read-only simulator config params
extern Grid grid;  // 2D arena where the individuals live
extern Signals signals;  // pheromone layers
extern People people;   // container of all the individuals

extern RandomUintGenerator randomUint;
#pragma omp threadprivate(randomUint)
extern void simulator(int argc, char **argv);

} // end namespace BS

#endif // SIMULATOR_H_INCLUDED
