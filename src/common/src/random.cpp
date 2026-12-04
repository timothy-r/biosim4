// random.cpp

// A generator can be seeded reproducibly and given a distinct stream number.

#include "../include/random.h"

#include <cassert>
#include <random>
#include <ctime>
#include <climits>


namespace BS {


// If parameter p.deterministic is true, we'll initialize the RNG with
// the given seed and stream; otherwise initialize
// the RNG with a random seed. This initializes both the Marsaglia and
// the Jenkins algorithms. The member function operator() determines
// which algorithm is actually used.
void RandomUintGenerator::initialize(bool deterministic, unsigned RNGSeed, unsigned stream)
{
    if (deterministic) {
        // Initialize Marsaglia. Overflow wrap-around is ok. We just want
        // the four parameters to be unrelated. In the extremely unlikely
        // event that a coefficient is zero, we'll force it to an arbitrary
        // non-zero value. Each thread uses a different seed, yet
        // deterministic per-thread.
        rngx = RNGSeed + 123456789 + stream;
        rngy = RNGSeed + 362436000 + stream;
        rngz = RNGSeed + 521288629 + stream;
        rngc = RNGSeed + 7654321 + stream;
        rngx = rngx != 0 ? rngx : 123456789;
        rngy = rngy != 0 ? rngy : 123456789;
        rngz = rngz != 0 ? rngz : 123456789;
        rngc = rngc != 0 ? rngc : 123456789;

        // Initialize Jenkins determinstically per-thread:
        a = 0xf1ea5eed;
        b = c = d = RNGSeed + stream;
        if (b == 0) {
            b = c = d + 123456789;
        }
    } else {
        // Non-deterministic initialization.
        // First we will get a random number from the built-in mt19937
        // (Mersenne twister) generator and use that to derive the
        // starting coefficients for the Marsaglia and Jenkins RNGs.
        // We'll seed mt19937 with time(), but that has a coarse
        // resolution and multiple threads might be initializing their
        // instances at nearly the same time, so we'll add the thread
        // number to uniquely seed mt19937 per-thread.
        std::mt19937 generator(std::time(nullptr) + stream);

        // Initialize Marsaglia, but don't let any of the values be zero:
        do { rngx = generator(); } while (rngx == 0);
        do { rngy = generator(); } while (rngy == 0);
        do { rngz = generator(); } while (rngz == 0);
        do { rngc = generator(); } while (rngc == 0);

        // Initialize Jenkins, but don't let any of the values be zero:
        a = 0xf1ea5eed;
        do { b = c = d = generator(); } while (b == 0);
    }
}


// This returns a random 32-bit integer. Neither the Marsaglia nor the Jenkins
// algorithms are of cryptographic quality, but we don't need that. We just need
// randomness of shotgun quality. The Jenkins algorithm is the fastest.
// The Marsaglia algorithm is from http://www0.cs.ucl.ac.uk/staff/d.jones/GoodPracticeRNG.pdf
// where it is attributed to G. Marsaglia.
//
uint32_t RandomUintGenerator::operator()()
{
    if (false) {
        // Marsaglia algorithm
        uint64_t t, a = 698769069ULL;
        rngx = 69069 * rngx + 12345;
        rngy ^= (rngy << 13);
        rngy ^= (rngy >> 17);
        rngy ^= (rngy << 5); /* y must never be set to zero! */
        t = a * rngz + rngc;
        rngc = (t >> 32);/* Also avoid setting z=c=0! */
        return rngx + rngy + (rngz = t);
    } else {
        // Jenkins algorithm
        #define rot32(x,k) (((x)<<(k))|((x)>>(32-(k))))
        uint32_t e = a - rot32(b, 27);
        a = b ^ rot32(c, 17);
        b = c + d;
        c = d + e;
        d = e + a;
        return d;
    }
}


// Returns an unsigned integer between min and max, inclusive.
// Sure, there's a bias when using modulus operator where (max - min) is not
// a power of two, but we don't care if we generate one value a little more
// often than another. Our randomness does not have to be high quality.
// We do care about speed, because this will get called inside deeply nested
// inner loops. Alternatively, we could create a standard C++ "distribution"
// object here, but we would first need to investigate its overhead.
//
unsigned RandomUintGenerator::operator()(unsigned min, unsigned max)
{
    assert(max >= min);
    const auto value = (*this)();
    if (min == 0 && max == UINT_MAX) {
        return value;
    }
    return (value % (max - min + 1)) + min;
}


} // end namespace BS
