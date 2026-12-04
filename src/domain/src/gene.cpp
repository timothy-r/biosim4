#include "../include/gene.h"
#include "../../common/include/random.h"

namespace BS
{
    
    Gene Gene::random(RandomUintGenerator &generator)
    {
        Gene gene;
        gene.sourceType = generator() & 1;
        gene.sourceNum = static_cast<uint16_t>(generator(0, 0x7fff));
        gene.sinkType = generator() & 1;
        gene.sinkNum = static_cast<uint16_t>(generator(0, 0x7fff));
        gene.weight = generator(0, 0xffff) - 0x8000;
        return gene;
    }

    float Gene::weightAsFloat() const 
    { 
        return weight / 8192.0; 
    }

    bool Gene::operator== (const Gene& g1) const
    {
        return g1.sinkNum == sinkNum
            && g1.sourceNum == sourceNum
            && g1.sinkType == sinkType
            && g1.sourceType == sourceType
            && g1.weight == weight;
    }

    bool Gene::operator!= (const Gene& g1) const
    {
        return g1.sinkNum != sinkNum
            || g1.sourceNum != sourceNum
            || g1.sinkType != sinkType
            || g1.sourceType != sourceType
            || g1.weight != weight;
    }

} // namespace BS