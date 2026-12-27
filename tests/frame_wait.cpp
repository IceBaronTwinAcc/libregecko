#include "gex/platform/timer.h"

#include <cstdio>
#include <cstdlib>

namespace {
std::uint32_t now;
unsigned sleeps;
std::uint32_t delay;
} // namespace

std::uint32_t gex_milliseconds() {
    return now;
}

void gex_sleep(std::uint32_t milliseconds) {
    if (!milliseconds)
        std::abort();
    ++sleeps;
    now += milliseconds + delay;
}

int main() {
    now = UINT32_MAX - 5;
    gex_wait_until(4);
    if (now != 4 || sleeps > 2)
        return 1;
    sleeps = 0;
    gex_wait_until(now - 1);
    if (sleeps)
        return 1;
    delay = 10;
    gex_wait_until(now + 5);
    if (sleeps != 1)
        return 1;
    std::puts("Wrapping deadlines and late wakeups PASS");
}
