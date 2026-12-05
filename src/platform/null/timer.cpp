#include "gex/platform/timer.h"

#include <chrono>
#include <cstdlib>
#include <thread>

std::uint32_t gex_milliseconds() {
    using namespace std::chrono;
    return static_cast<std::uint32_t>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

std::uint32_t gex_worker_milliseconds() {
    return gex_milliseconds();
}

void gex_sleep(std::uint32_t milliseconds) {
    if (milliseconds == 0)
        std::this_thread::yield();
    else
        std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
}

void gex_debug_break() {
    std::abort();
}
