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

struct ImageStruct {
    int width;
    int height;
    int x_offset;
    int y_offset;
    union {
        std::uint8_t flags;
        std::uint8_t field16_0x10;
    };
    std::uint8_t pad;
    union {
        short cacheSlot;
        short field_0x12_CacheSlotNumber;
    };
    union {
        short firstTile;
        short field_0x14_Image;
    };
    std::uint8_t pad16[6];
    union {
        short expanded;
        short field24_0x1c;
    };
};

static_assert(sizeof(DR_MODE) == 12, "DR_MODE must be 12 bytes");
static_assert(sizeof(SPRT) == 20, "SPRT must be 20 bytes");
static_assert(sizeof(QuadPacket) == 40, "QuadPacket must be 40 bytes");
static_assert(offsetof(ImageStruct, cacheSlot) == 0x12, "ImageStruct cache slot offset");
static_assert(offsetof(ImageStruct, firstTile) == 0x14, "ImageStruct first tile offset");
static_assert(offsetof(ImageStruct, expanded) == 0x1c, "ImageStruct expanded offset");
static_assert(offsetof(ImageStruct, field16_0x10) == 0x10, "ImageStruct flags offset");
static_assert(sizeof(ImageStruct) == 0x20, "ImageStruct must be 0x20 bytes");
