#pragma once

#include <stdint.h>

static inline void jag_restore_objects(uint32_t *destination, const uint32_t *source, unsigned count) {
    for (unsigned i = 0; i < count; ++i) {
        destination[0] = source[0];
        destination[1] = source[1];
        destination += 4;
        source += 2;
    }
}
