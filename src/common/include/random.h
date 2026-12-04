#ifndef RANDOM_H_INCLUDED
#define RANDOM_H_INCLUDED

// See random.cpp for notes.

#include <cstdint>
#include <climits>

namespace BS {


struct RandomUintGenerator{
private:
    // for the Marsaglia algorithm
    uint32_t rngx;
    uint32_t rngy;
    uint32_t rngz;
    uint32_t rngc;
    // for the Jenkins algorithm
    uint32_t a, b, c, d;
public:
    void initialize(bool deterministic, unsigned RNGSeed, unsigned stream = 0);
    uint32_t operator()();
    unsigned operator()(unsigned min, unsigned max);
};

constexpr uint32_t RANDOM_UINT_MAX = 0xffffffff;

} // end namespace BS

#endif // RANDOM_H_INCLUDED
