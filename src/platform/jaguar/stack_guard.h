#pragma once

#include <cstdint>

extern "C" {
extern std::uint32_t __jaguar_gpu_stack_guard[64], __jaguar_dsp_stack_guard[64];
}

namespace gex::jaguar {
inline void initialize_stack_guard(std::uint32_t *guard) {
    for (unsigned i = 0; i < 64; ++i)
        guard[i] = 0xa53c6d91;
}

inline bool stack_guard_intact(const volatile std::uint32_t *guard) {
    for (unsigned i = 0; i < 64; ++i)
        if (guard[i] != 0xa53c6d91)
            return false;
    return true;
}
} // namespace gex::jaguar
