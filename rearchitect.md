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

# domain contains classes that form the domain model

* Declare class responsibilities and the domain model first
* Find other domain models hidden in the procedural code

    * Individual
        * Individual::getSensor method to People class?

# application

* Review how `Simulation` reads reloadable settings from `ParamManager`.
    * `Params::startup` groups the settings fixed at initialization. Review the remaining settings by consumer and pass narrower values where it clarifies who owns them.
    * Preserve the generation boundary for reloads. Output for the finished generation uses the outgoing settings. Parent selection and world rebuilding use the reloaded settings.

# storage
* save & load state?

# presentation

* image file
* real-time

# Gene
* add more methods at least

# People & Grid

* think about how People interacts with Grid and Individual
* also how an Individual behaviour is a combination of its position on the grid, its neural network & the pheremones, should it have a reference to the Grid?

* grid is used directly to understand the game area

# Questions

[] How much has the presentation of the simulation affected the design of the domain?
[] The Grid is the environment of the experiment, as such it's part of the domain, since the experiment takes place in an environment of Individuals with their neighbors
