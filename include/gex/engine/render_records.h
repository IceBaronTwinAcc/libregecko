#pragma once

#include <cstddef>
#include <cstdint>

struct DR_MODE {
    int tag;
    unsigned int code[2];
};

struct SPRT {
    int tag;
    unsigned char r0, g0, b0, code;
    short x0, y0;
    unsigned char u0, v0;
    union {
        unsigned short clut;
        unsigned short paletteSlot;
    };
    short w, h;
};

struct QuadPacket {
    unsigned int words[10];
};

static_assert(sizeof(DR_MODE) == 12, "DR_MODE must be 12 bytes");
static_assert(sizeof(SPRT) == 20, "SPRT must be 20 bytes");
static_assert(sizeof(QuadPacket) == 40, "QuadPacket must be 40 bytes");
