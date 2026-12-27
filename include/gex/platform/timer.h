#pragma once

#include <cstdint>

std::uint32_t gex_milliseconds();
std::uint32_t gex_worker_milliseconds();
void gex_sleep(std::uint32_t milliseconds);
void gex_debug_break();

inline void gex_wait_until(std::uint32_t deadline) {
    for (;;) {
        const auto remaining = static_cast<std::int32_t>(deadline - gex_milliseconds());
        if (remaining <= 0)
            return;
        gex_sleep(remaining > 1 ? static_cast<std::uint32_t>(remaining - 1) : 1u);
    }
}
