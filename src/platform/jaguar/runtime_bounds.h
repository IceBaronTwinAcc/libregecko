#pragma once

#include "gex/platform/fs.h"
#include <cstddef>
#include <cstdint>

namespace gex::jaguar {
inline bool move_heap_break(std::uintptr_t current, std::uintptr_t floor, std::uintptr_t limit,
                            std::ptrdiff_t increment, std::uintptr_t &next) {
    if (current < floor || current > limit)
        return false;
    if (increment < 0) {
        const auto amount = static_cast<std::uintptr_t>(-(increment + 1)) + 1;
        if (amount > current - floor)
            return false;
        next = current - amount;
    } else {
        const auto amount = static_cast<std::uintptr_t>(increment);
        if (amount > limit - current)
            return false;
        next = current + amount;
    }
    return true;
}

inline bool seek_position(std::uint32_t current, std::uint32_t size, std::int64_t distance, AssetOrigin origin,
                          std::uint32_t &next) {
    std::uint32_t base;
    switch (origin) {
    case AssetOrigin::Begin:
        base = 0;
        break;
    case AssetOrigin::Current:
        base = current;
        break;
    case AssetOrigin::End:
        base = size;
        break;
    default:
        return false;
    }
    if (base > size)
        return false;
    if (distance < 0) {
        const auto amount = static_cast<std::uint64_t>(-(distance + 1)) + 1;
        if (amount > base)
            return false;
        next = base - static_cast<std::uint32_t>(amount);
    } else {
        if (static_cast<std::uint64_t>(distance) > size - base)
            return false;
        next = base + static_cast<std::uint32_t>(distance);
    }
    return true;
}
} // namespace gex::jaguar
