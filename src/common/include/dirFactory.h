#pragma once
#include "dir.h"

namespace BS {

    struct RandomUintGenerator;

    /**
     * Creates random directions using a supplied generator.
     *
    */
    class DirFactory
    {
        public:
            static Dir random8(RandomUintGenerator &generator);
    };



}