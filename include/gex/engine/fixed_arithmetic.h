#pragma once

#include <stdint.h>

namespace gex {
inline int32_t signed_word_value(uint32_t bits) {
    return bits <= INT32_MAX ? static_cast<int32_t>(bits) : -1 - static_cast<int32_t>(~bits);
}

inline int16_t signed_half_value(uint16_t bits) {
    const auto inverse = static_cast<uint16_t>(~bits);
    return bits <= INT16_MAX ? static_cast<int16_t>(bits) : static_cast<int16_t>(-1 - static_cast<int16_t>(inverse));
}

inline int32_t wrap_add(int32_t a, int32_t b) {
    return signed_word_value(static_cast<uint32_t>(a) + static_cast<uint32_t>(b));
}

inline int32_t wrap_subtract(int32_t a, int32_t b) {
    return signed_word_value(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
}

inline int32_t wrap_multiply(int32_t a, int32_t b) {
    return signed_word_value(
        static_cast<uint32_t>(static_cast<uint64_t>(static_cast<uint32_t>(a)) * static_cast<uint32_t>(b)));
}

inline int32_t arithmetic_shift(int32_t value, unsigned bits) {
    return value >= 0 ? value >> bits : -1 - ((-1 - value) >> bits);
}
} // namespace gex
