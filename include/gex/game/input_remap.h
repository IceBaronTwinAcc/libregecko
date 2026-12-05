#pragma once

#include <cstddef>

struct Remap {
    char saved[16];
    union {
        char name[16];
        char keyName[16];
    };

    int defKey;
    int key;
    int id;
    char pad[16];
};

static_assert(offsetof(Remap, defKey) == 0x20, "Remap default key offset");
static_assert(offsetof(Remap, key) == 0x24, "Remap key offset");
static_assert(offsetof(Remap, id) == 0x28, "Remap id offset");
static_assert(sizeof(Remap) == 0x3c, "Remap must be 0x3c bytes");
