#include "dc_platform.h"

#include "gex/platform/timer.h"

#include <arch/irq.h>
#include <dc/vblank.h>
#include <kos/genwait.h>
#include <kos/thread.h>

#include <atomic>
#include <cstdlib>

namespace {

volatile std::uint32_t g_vblank_ticks = 0;
int g_vblank_handle = -1;
int g_vblank_wait_obj = 0;

void vblank_callback(std::uint32_t /*code*/, void * /*data*/) {
    g_vblank_ticks = g_vblank_ticks + 1;
    genwait_wake_all(&g_vblank_wait_obj);
}

} // namespace

namespace gex::dc {

void init_vblank() {
    if (g_vblank_handle < 0)
        g_vblank_handle = vblank_handler_add(vblank_callback, nullptr);
}

void shutdown_vblank() {
    if (g_vblank_handle >= 0) {
        vblank_handler_remove(g_vblank_handle);
        g_vblank_handle = -1;
    }
}

void wait_vblank() {
    if (g_vblank_handle < 0) {
        thd_pass();
        return;
    }
    const int old = irq_disable();
    const std::uint32_t start = g_vblank_ticks;
    while (g_vblank_ticks == start)
        genwait_wait(&g_vblank_wait_obj, "gex_vblank", 50, nullptr);
    irq_restore(old);
}

std::uint32_t vblank_count() {
    return g_vblank_ticks;
}

} // namespace gex::dc

// Avoid KOS timer_ms_gettime* in hot paths (JM-15); derive ms from 60 Hz vblank ticks.
std::uint32_t gex_milliseconds() {
    const std::uint32_t ticks = g_vblank_ticks;
    return static_cast<std::uint32_t>((static_cast<std::uint64_t>(ticks) * 1000u) / 60u);
}

std::uint32_t gex_worker_milliseconds() {
    return gex_milliseconds();
}

void gex_sleep(std::uint32_t milliseconds) {
    if (milliseconds == 0)
        thd_pass();
    else
        thd_sleep(static_cast<int>(milliseconds));
}

void gex_debug_break() {
    std::abort();
}
