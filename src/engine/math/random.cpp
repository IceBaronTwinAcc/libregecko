// --- utl_really_random ---
#include "gex/engine/math_api.h"
// Nonzero bound is a caller precondition: original code also divides by zero for bound=0.
extern "C" int UTL_ReallyRandom(int bound) {
    unsigned short bits;
    for (bits = (unsigned short)bound; bits; bits >>= 1) {
        if ((int)gRandomStatePrimary > 0)
            gRandomStatePrimary *= 2;
        else
            gRandomStatePrimary = gRandomStatePrimary * 2 ^ 0x1d872b41u;
    }
    return (int)(gRandomStatePrimary & 0x7fffffffu) % bound;
}

// --- utl_really_random32 ---
// Signed positivity selects feedback; unsigned arithmetic preserves 32-bit wraparound.
extern "C" unsigned int UTL_ReallyRandom32() {
    if ((int)gRandomStateSecondary > 0)
        gRandomStateSecondary *= 2;
    else
        gRandomStateSecondary = gRandomStateSecondary * 2 ^ 0x1d872b41u;
    return gRandomStateSecondary;
}
