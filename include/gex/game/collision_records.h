#pragma once

#include <cstddef>

struct HitBox {
    int left;
    int top;
    int right;
    int bottom;
};

static_assert(sizeof(HitBox) == 16, "HitBox must be 16 bytes");

struct CFrame {
    unsigned int flags;
    unsigned char _pad4[0x10 - 4];
    HitBox *boxes;
};

static_assert(offsetof(CFrame, boxes) == 0x10, "CFrame boxes offset");
