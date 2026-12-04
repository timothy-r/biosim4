#include "./test_helper.h"
#include "../../common/include/random.h"

namespace BS
{
    
    Gene makeRandomGene()
    {
        static RandomUintGenerator generator = [] {
            RandomUintGenerator seeded;
            seeded.initialize(true, 12345);
            return seeded;
        }();
        Gene gene;

        gene.sourceType = generator() & 1;
        gene.sourceNum = (uint16_t)generator(0, 0x7fff);
        gene.sinkType = generator() & 1;
        gene.sinkNum = (uint16_t)generator(0, 0x7fff);
        gene.weight =  generator(0, 0xffff) - 0x8000;


        return gene;
    }

    Gene makeGene(uint16_t sourceType, uint16_t sourceNum, uint16_t sinkType, uint16_t sinkNum, uint16_t weight)
    {
        Gene gene;

        gene.sourceType = sourceType;
        gene.sourceNum = sourceNum;
        gene.sinkType = sinkType;
        gene.sinkNum = sinkNum;
        gene.weight = weight;
        return gene;
    }

} // namespace BS