#pragma once

typedef struct TileAttribute {
    unsigned int flags;
    int rest[7];
} TileAttribute;

static_assert(sizeof(TileAttribute) == 32, "TileAttribute must be 32 bytes");
