#include "gex/platform/timer.h"

#include <ogc/lwp.h>
#include <ogc/lwp_watchdog.h>

#include <cstdlib>
#include <unistd.h>

std::uint32_t gex_milliseconds() {
    return static_cast<std::uint32_t>(ticks_to_millisecs(gettime()));
}

std::uint32_t gex_worker_milliseconds() {
    return gex_milliseconds();
}

void gex_sleep(std::uint32_t milliseconds) {
    if (!milliseconds)
        LWP_YieldThread();
    else {
        sleep(milliseconds / 1000);
        usleep((milliseconds % 1000) * 1000);
    }
}

void gex_debug_break() {
    std::abort();
}
