#pragma once

typedef struct LevelEntry {
    unsigned short info;
    unsigned char rest[6];
} LevelEntry;

static_assert(sizeof(LevelEntry) == 8, "LevelEntry must be 8 bytes");
