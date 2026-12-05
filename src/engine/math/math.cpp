#include <cstdint>
#include "gex/engine/quarter_sine.h"
#include "gex/engine/math_api.h"

// --- math_multiply_fixed_16_16 ---
extern "C" {
int math_multiply_fixed_16_16(int a, int b) {
    int bhi;
    int alo;
    int blo;
    int ahi;
    bhi = b >> 16;
    blo = b & 0xffff;
    alo = a & 0xffff;
    ahi = a >> 16;
    return ahi * ((b & 0xffff0000) + blo) + bhi * alo + ((blo * alo) >> 16);
}
}

// --- math_multiply_signed_fixed_16_16 ---

extern "C" {
int math_multiply_signed_fixed_16_16(int a, int b) {
    int absoluteA;
    int absoluteB;
    int aHigh;
    int aLow;
    int bHigh;
    int bLow;
    int result;
    absoluteA = a < 0 ? -a : a;
    absoluteB = b < 0 ? -b : b;
    aHigh = absoluteA >> 16;
    bLow = absoluteB & 0xffff;
    aLow = absoluteA & 0xffff;
    bHigh = absoluteB >> 16;
    result = ((absoluteB & 0xffff0000) + bLow) * aHigh + bHigh * aLow + ((bLow * aLow) >> 16);
    if ((a > 0) != (b > 0))
        result = -result;
    return result;
}
}

// --- math_quantize_direction_between_points ---
extern "C" {
int abs(int);
int math_quantize_direction_between_points(int sourceX, int sourceY, int targetX, int targetY) {
    int dx;
    unsigned int flags = 0;
    int dy;
    int adx, ady;

    dx = targetX - sourceX;
    dy = targetY - sourceY;
    adx = abs(dx);
    ady = abs(dy);

    if (dx > 0)
        flags = 1;
    if (dy > 0)
        flags |= 2;

    if (adx > ady) {
        flags |= 4;
        if ((adx >> 1) > ady)
            flags |= 8;
    } else {
        if ((ady >> 1) > adx)
            flags |= 8;
    }

    return gDirectionByQuantizedVectorFlags[flags];
}
}

// --- math_rescale_vector_components ---
extern "C" {
int abs(int);
void math_rescale_vector_components(int *xComponent, int *yComponent) {
    int threshold = 0x10000;
    int m1 = abs(*xComponent);
    int m2 = abs(*yComponent);
    int m = m1 > m2 ? m1 : m2;
    int32_t count = 0;
    while (count < 8 && threshold <= m) {
        threshold += threshold;
        count += 1;
    }
    int shift = 3 - count;
    if (shift > 0) {
        *xComponent <<= shift;
        *yComponent <<= (unsigned)shift;
    } else if (shift < 0) {
        *xComponent >>= -shift;
        *yComponent >>= -shift;
    }
}
}

// --- math_rotate_angle_back_half_turn ---
extern "C" {
extern "C" int math_rotate_angle_back_half_turn(int sectorIndex) {
    sectorIndex -= 0x800000;
    if (sectorIndex < 0)
        sectorIndex += 0x1000000;
    return sectorIndex;
}
}

// --- math_rotate_angle_back_quarter_turn ---
extern "C" {
extern "C" int math_rotate_angle_back_quarter_turn(int sectorIndex) {
    sectorIndex -= 0x400000;
    if (sectorIndex < 0)
        sectorIndex += 0x1000000;
    return sectorIndex;
}
}

// --- math_rotate_angle_back_three_quarter_turns ---
extern "C" {
extern "C" int math_rotate_angle_back_three_quarter_turns(int sectorIndex) {
    sectorIndex -= 0xC00000;
    if (sectorIndex < 0)
        sectorIndex += 0x1000000;
    return sectorIndex;
}
}

// --- math_sample_half_turn_wave_over_interval ---
extern "C" {
// VC4 orders commutative operands/registers by internal symbol numbering,

int math_sample_half_turn_wave_over_interval(int start, int end, int position) {
    return (
        (((position - start) << 7) / (end - start)) < 0
            ? -((-(((position - start) << 7) / (end - start))) > 256
                    ? (((-(((position - start) << 7) / (end - start))) % 256) > 128
                           ? -((((-(((position - start) << 7) / (end - start))) % 256) - 128) > 64
                                   ? gex::quarter_sine(256, -(((-(((position - start) << 7) / (end - start))) % 256)))
                                   : gex::quarter_sine(-128, ((-(((position - start) << 7) / (end - start))) % 256)))
                           : (((-(((position - start) << 7) / (end - start))) % 256) > 64
                                  ? gex::quarter_sine(128, -((-(((position - start) << 7) / (end - start))) % 256))
                                  : gex::quarter_sine(0, (-(((position - start) << 7) / (end - start))) % 256)))
                    : ((-(((position - start) << 7) / (end - start))) > 128
                           ? -(((-(((position - start) << 7) / (end - start))) - 128) > 64
                                   ? gex::quarter_sine(256, -((-(((position - start) << 7) / (end - start)))))
                                   : gex::quarter_sine(-128, (-(((position - start) << 7) / (end - start)))))
                           : ((-(((position - start) << 7) / (end - start))) > 64
                                  ? gex::quarter_sine(128, -(-(((position - start) << 7) / (end - start))))
                                  : gex::quarter_sine(0, -(((position - start) << 7) / (end - start))))))
            : ((((position - start) << 7) / (end - start)) > 256
                   ? (((((position - start) << 7) / (end - start)) % 256) > 128
                          ? -((((((position - start) << 7) / (end - start)) % 256) - 128) > 64
                                  ? gex::quarter_sine(256, -(((((position - start) << 7) / (end - start)) % 256)))
                                  : gex::quarter_sine(-128, ((((position - start) << 7) / (end - start)) % 256)))
                          : (((((position - start) << 7) / (end - start)) % 256) > 64
                                 ? gex::quarter_sine(128, -((((position - start) << 7) / (end - start)) % 256))
                                 : gex::quarter_sine(0, (((position - start) << 7) / (end - start)) % 256)))
                   : ((((position - start) << 7) / (end - start)) > 128
                          ? -(((((position - start) << 7) / (end - start)) - 128) > 64
                                  ? gex::quarter_sine(256, -((((position - start) << 7) / (end - start))))
                                  : gex::quarter_sine(-128, (((position - start) << 7) / (end - start))))
                          : ((((position - start) << 7) / (end - start)) > 64
                                 ? gex::quarter_sine(128, -(((position - start) << 7) / (end - start)))
                                 : gex::quarter_sine(0, ((position - start) << 7) / (end - start))))));
}
}
