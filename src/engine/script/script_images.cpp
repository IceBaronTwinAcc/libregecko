#include "gex/engine/script_images.h"

#include <cstdint>
#include <functional>
#include <vector>

namespace gex {
namespace {
struct ScriptImageRange {
    const unsigned char *base;
    size_t bytes;
};

std::vector<ScriptImageRange> &script_images() {
    static std::vector<ScriptImageRange> ranges;
    return ranges;
}
} // namespace

void register_script_image(const void *base, size_t bytes) {
    if (!base || bytes == 0)
        return;
    const auto *ptr = static_cast<const unsigned char *>(base);
    auto &ranges = script_images();
    for (auto &entry : ranges) {
        if (entry.base == ptr) {
            if (bytes > entry.bytes)
                entry.bytes = bytes;
            return;
        }
    }
    ranges.push_back({ptr, bytes});
}

void unregister_script_image(const void *base) {
    if (!base)
        return;
    const auto *ptr = static_cast<const unsigned char *>(base);
    auto &ranges = script_images();
    for (size_t i = ranges.size(); i > 0; --i) {
        if (ranges[i - 1].base == ptr) {
            ranges.erase(ranges.begin() + static_cast<ptrdiff_t>(i - 1));
            return;
        }
    }
}

bool script_image_odd_offset(const void *operand) {
    if (!operand)
        return false;
    const auto *ptr = static_cast<const unsigned char *>(operand);
    const std::less<const unsigned char *> precedes;
    const auto &ranges = script_images();
    for (size_t i = ranges.size(); i > 0; --i) {
        const auto &entry = ranges[i - 1];
        if (!precedes(ptr, entry.base) && precedes(ptr, entry.base + entry.bytes)) {
            const auto offset = static_cast<size_t>(ptr - entry.base);
            return (offset & 1u) != 0;
        }
    }
    return (reinterpret_cast<uintptr_t>(ptr) & 1u) != 0;
}
} // namespace gex
