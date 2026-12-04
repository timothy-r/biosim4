#include "../include/dirFactory.h"
#include "../include/compass.h"
#include "../include/random.h"

namespace BS {

    Dir DirFactory::random8(RandomUintGenerator &generator)
    {
        return Dir(Compass::N).rotate(generator(0, 7));
    }


} // namespace
