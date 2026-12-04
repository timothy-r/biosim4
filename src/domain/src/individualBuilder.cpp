#include "../include/individualBuilder.h"
#include "../../common/include/dirFactory.h"


namespace BS
{

    IndividualBuilder::IndividualBuilder(RandomUintGenerator &r, Grid &g, GenomeBuilder &builder,
                              unsigned dist, unsigned maxNumberNeurons) :
        randomUint{r}, grid{g}, genomeBuilder{builder}, longProbeDist{dist},
        maxNumberNeurons{maxNumberNeurons}
    {}

    /**
     * 
    */
    void IndividualBuilder::initIndividual(Individual &i, uint16_t index)
    {
        Coord loc = findEmptyLocation();

        i.initialize(
            index, 
            loc,
            genomeBuilder.makeRandomGenome(),
            DirFactory::random8(randomUint),
            longProbeDist,
            maxNumberNeurons
        );

        // place the indiv on the Grid
        grid.set(loc, index);
    }

    void IndividualBuilder::reinitIndividual(Individual &i, uint16_t index, const std::vector<std::shared_ptr<Genome>> &parentGenomes)
    {
        Coord loc = findEmptyLocation();

        i.initialize(
            index, 
            loc,
            genomeBuilder.generateChildGenome(parentGenomes),
            DirFactory::random8(randomUint),
            longProbeDist,
            maxNumberNeurons
        );

        // place the indiv on the Grid
        grid.set(loc, index);
    }

    Coord IndividualBuilder::findEmptyLocation() const
    {
        Coord loc;
        uint16_t size_x = grid.sizeX();
        uint16_t size_y = grid.sizeY();

        while (true) {
            loc.x = randomUint(0, size_x - 1);
            loc.y = randomUint(0, size_y - 1);
            if (grid.isEmptyAt(loc)) {
                break;
            }
        }
        return loc;
    }

} // namespace BS
