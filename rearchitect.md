[x] testing? Catch2?

[] use the Grid instance as the source of world size, don't refer to the parameters x & y apart from instantiating the grid

[] remove dependencies on globals - eg params instance

[x] move the static Dir::random8() method to a factory method - out of the Dir class

    * pass the dir instance to the Individual::initialise() method
        * instead of it calling Dir::random8()

    * executeActions() Action::MOVE_RANDOM
        * use the dirRandom8() factory method
        * DONE

# four layers, proposal

# common contains stand-alone classes not specific to this domain
* code to interact with a 2d world

    * Compass
    * Coord(inate)
    * Dir(ection)
    * Polar (coordinate)
    * Grid? is this just a container?
        * move global functions in getSensor.cpp to Grid class
        * createBarrier(Grid g, barrier_type) - move to a grid builder class

        * move visitNeighborhood to a GridVisitor class & interface
            * https://refactoring.guru/design-patterns/visitor?
            * GridVisitor v = BarrierCreatorVisitor(Grid g)

            * Grid::accept(GridVisitor v)
                * iterate through Coordinates calling
                    * visitor.visit(Coord loc)
        * or a Grid iterator to iterate over points on the grid

        * add layers to the Grid data type? - for use by signals
            * Layer struct in signals is a variety of Grid

        * add an explicit Grid::setBarrier(Coord loc) method


    * RandomUintGenerator

# domain contains classes that form the domain model

* Declare class responsibilities and the domain model first
* Find other domain models hidden in the procedural code

    [x] Individual
        * convert to a class
        * create an IndividualBuilder class
        * move feedForward method to individual.cpp
        * Individual::getSensor method to People class?
        * Individual::createWiringFromGenome - move to a builder / factory?
        * move Individual::feedForward to be a NeuralNet class method?

    [x] People
        * make into a wrapper around grid, pass grid instance to constructor
        * change
        if (grid.isInBounds(otherLoc) && grid.isOccupiedAt(otherLoc)) {
                Individual &indiv2 = people.getIndividual(otherLoc);
        }

        * to
            if people.hasIndiv(loc){
                Individual &indiv2 = people.getIndividual(loc);
            }

    [x] Gene
    [x] Genome - convert to a class
    [x] Signals
    [x] Sensor
    [x] Actions
    [x] genome-compare.cpp
    [x] factory / builders of the domain

* Apply internal actions in `Individual` and world actions through the domain `executeActions()` function.

# application

`src/application` builds `biosim4_application`. `Simulation` uses `SimulationOutput` to call reporting and video code.
* classes / code
    * Simulator class
    * `Simulation::endOfStep()`
    * `Simulation::endOfGeneration()`
    * Params class
    * `Simulation::spawnNewGeneration()`
        * convert to a world builder class - build grid, creates a population
    * `Simulation::passedSurvivalCriterion()`
        * move the grid logic into Grid class, eg is a location inside a Grid area
        * the application code is the parts that decide how to calculate if an individual survives


* uses the domain for a specific application / demonstration of the domain model
* instantiates the domain
* uses it's parameters to build the world

# storage
* save & load state?

# presentation

`src/presentation` builds `biosim4_presentation` and owns the OpenCV dependency. `src/main.cpp` wires the application and presentation together.

* Text
* image file
* video file
* real-time

* code / classes
    * analysis.cpp
    * imageWriter.cpp - decouple from the biosim application
    * image / video generation


# Gene
* convert to a class? add more methods at least

* move Gene::makeRandomWeight to a Gene factory class, it's only used by makeRandomGene()
* move makeRandomGenome() to Genome or Gene factory too

* move genesMatch to Gene == operator?
* move global Gene comparison methods to Gene

    * jaro_winkler_distance(g1, g2);
    * hammingDistanceBits(g1, g2);
    * hammingDistanceBytes(g1, g2);

* move genomeSimilarity to Gene - remove the global p

* move geneticDiversity to people

# genome.cpp contains global procedural functions to operate on the Genome
* make Genome into a class with this methods

# People & Grid

* think about how People interacts with Grid and Individual
* also how an Individual behaviour is a combination of its position on the grid, its neural network & the pheremones, Individual uses global Grid instance, should it have a reference?

* grid is used directly to understand the game area

* `Simulation::spawnNewGeneration()` selects survivors and starts the next generation.

* People::drainMoveQueue


* rewrite 'Individual move' as a Grid method? moving individuals must then be declared as a responsibility of Grid

bool Grid::moveIndiv(Individual i, Coord newLoc)
{
    if (isEmptyAt(newLoc)) {
        Dir moveDir = (newLoc - indiv.loc).asDir();
        set(indiv.loc, 0);
        set(newLoc, indiv.index);
        indiv.loc = newLoc;
        indiv.lastMoveDir = moveDir;
        return true;
    } else {
        return false;
    }

}

# Questions

[] How much has the presentation of the simulation affected the design of the domain?
[] The Grid is the environment of the experiment, as such it's part of the domain, since the experiment takes place in an environment of Individuals with their neighbors
*
