#pragma once

#include "gex/engine/block_requests.h"

namespace gex {
unsigned char *first_glob_script_set(const void *glob);

inline unsigned char *glob_script_target(unsigned char *set, unsigned index) {
    if (!set)
        return nullptr;
    for (unsigned i = 0;; ++i) {
        const auto displacement = archive_word(set + 4 * i);
        if (!displacement || (displacement & 0xffff0000u))
            return nullptr;
        if (i == index)
            return set + displacement;
    }
}
} // namespace gex
