#pragma once

#include <stdint.h>

namespace gex {
template <typename T> inline T &byte_offset_ref(void *address) {
    return *reinterpret_cast<T *>(address);
}

template <typename T> inline const T &byte_offset_ref(const void *address) {
    return *reinterpret_cast<const T *>(address);
}

template <typename T> inline T &byte_offset_ref(uintptr_t address) {
    return *reinterpret_cast<T *>(address);
}

inline uint16_t load_native_u16(const void *bytes) {
    uint16_t value;
    __builtin_memcpy(&value, bytes, sizeof(value));
    return value;
}

inline int16_t load_native_i16(const void *bytes) {
    int16_t value;
    __builtin_memcpy(&value, bytes, sizeof(value));
    return value;
}

inline void store_native_u16(void *bytes, uint16_t value) {
    __builtin_memcpy(bytes, &value, sizeof(value));
}

inline uint32_t load_native_u32(const void *bytes) {
    uint32_t value;
    __builtin_memcpy(&value, bytes, sizeof(value));
    return value;
}

inline void store_native_u32(void *bytes, uint32_t value) {
    __builtin_memcpy(bytes, &value, sizeof(value));
}
} // namespace gex
