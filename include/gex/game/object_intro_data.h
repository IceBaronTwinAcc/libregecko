#pragma once

#include "gex/engine/archive_file.h"
#include "gex/engine/fixed_arithmetic.h"
#include "gex/game/object_intro.h"

#include <cstdlib>

extern "C" void assert_fail(const char *, ...);

namespace gex {
[[noreturn]] inline void invalid_intro(const char *message) {
    assert_fail("%s", message);
    std::abort();
}

inline void validate_intro(const ObjectIntroTracker &tracker) {
    if (tracker.count < 0 || tracker.count > 65536)
        invalid_intro("invalid object intro count");
    if (tracker.count && (!tracker.objects || !tracker.callback))
        invalid_intro("missing object intro data or callback");
}

inline unsigned char *intro_entry(const ObjectIntroTracker &tracker, int32_t index) {
    if (index < 0 || index >= tracker.count)
        invalid_intro("invalid object intro index");
    return tracker.objects + static_cast<size_t>(index) * 16;
}

inline int32_t intro_x(const unsigned char *entry) {
    return signed_word_value(archive_word(entry) & UINT32_C(0xffff0000));
}

inline int32_t intro_y(const unsigned char *entry) {
    return signed_word_value(archive_word(entry) << 16);
}

inline unsigned char *intro_sorted_y(const ObjectIntroTracker &tracker, int32_t index) {
    return intro_entry(tracker, archive_word(intro_entry(tracker, index) + 4) >> 16);
}
} // namespace gex
