# common contains stand-alone classes not specific to this domain
* code to interact with a 2d world

    * Grid? is this just a container?
        * move visitNeighborhood to a GridVisitor class & interface
            * https://refactoring.guru/design-patterns/visitor?
            * GridVisitor v = BarrierCreatorVisitor(Grid g)

            * Grid::accept(GridVisitor v)
                * iterate through Coordinates calling
                    * visitor.visit(Coord loc)
        * or a Grid iterator to iterate over points on the grid

        * add layers to the Grid data type? - for use by signals
            * Layer struct in signals is a variety of Grid

# domain contains classes that form the domain model

* Declare class responsibilities and the domain model first
* Find other domain models hidden in the procedural code

    * Individual
        * Individual::getSensor method to People class?
        * Individual::createWiringFromGenome - move to a builder / factory?

    * People
        * change
        if (grid.isInBounds(otherLoc) && grid.isOccupiedAt(otherLoc)) {
                Individual &indiv2 = people.getIndividual(otherLoc);
        }

        * to
            if people.hasIndiv(loc){
                Individual &indiv2 = people.getIndividual(loc);
            }

# application

* classes / code
    * `Simulation::spawnNewGeneration()`
        * convert to a world builder class - build grid, creates a population

* Audit how `Params` is used to share state across the application and presentation.
    * Separate configuration settings from mutable run state, starting with `parameterChangeGenerationNumber`. Give each runtime value an explicit owner.
    * Replace long-lived references to `Params` with the specific settings or values each consumer needs. Verify that configuration reloads still take effect at the intended generation.

# storage
* save & load state?

# presentation

* image file
* real-time

* code / classes
    * imageWriter.cpp - decouple from the biosim application
# Gene
* add more methods at least

* move Gene::makeRandomWeight to a Gene factory class, it's only used by makeRandomGene()
# People & Grid

* think about how People interacts with Grid and Individual
* also how an Individual behaviour is a combination of its position on the grid, its neural network & the pheremones, should it have a reference to the Grid?

* grid is used directly to understand the game area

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
