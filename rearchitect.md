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

* Review the settings `Simulation` reads at the generation boundary. Pass narrower settings to each operation where that clarifies ownership.
    * Keep video and graph output before the reload. Apply reloaded settings to parent selection, epoch logging, and world rebuilding.

# storage
* save & load state?

# presentation

* image file
* real-time

# People & Grid

* think about how People interacts with Grid and Individual
* also how an Individual behaviour is a combination of its position on the grid, its neural network & the pheremones, should it have a reference to the Grid?

* grid is used directly to understand the game area

# Target

* Display information about a running simulation
* Allow interactive changes to a simulation
* Update the biosim application code to accept dynamic changes to currently hardcoded settings

* Provide an API to control a simulation
* Expose the API over HTTP
* Expose the simulation controls via tools in an MCP server
* recording simulations for analytics
* publish metrics of a simulation
* store metrics - RDBMS? elastic search?
* analysis code based on data

# Questions

[] How much has the presentation of the simulation affected the design of the domain?
[] The Grid is the environment of the experiment, as such it's part of the domain, since the experiment takes place in an environment of Individuals with their neighbors
