#include "dc_platform.h"
#include "pal_frame_pacer.h"
#include "frame_diagnostics.h"

#include "gex/engine/perf_overlay.h"
#include "gex/platform/dreamcast_video.h"
#include "gex/platform/timer.h"

#include <arch/irq.h>
#include <arch/timer.h>
#include <dc/vblank.h>
#include <kos/genwait.h>
#include <kos/thread.h>

#include <cstdio>
#include <cstdlib>

namespace {

volatile std::uint32_t g_vblank_ticks = 0;
int g_vblank_handle = -1;
int g_vblank_wait_obj = 0;
bool g_pal = false;
bool g_pal_frame_pending = false;
gex::dc::PalFramePacer g_pal_pacer;

void vblank_callback(std::uint32_t /*code*/, void * /*data*/) {
    gex::dc::sample_frame_cpu();
    g_vblank_ticks = g_vblank_ticks + 1;
    genwait_wake_all(&g_vblank_wait_obj);
}

} // namespace

namespace gex::dc {

void init_vblank(bool pal) {
    g_pal = pal;
    g_pal_pacer = {};
    g_pal_frame_pending = false;
    g_vblank_handle = vblank_handler_add(vblank_callback, nullptr);
    if (g_vblank_handle < 0)
        std::fputs("[GEX DC] Could not register the VBlank timer\n", stderr);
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

bool begin_paced_frame() {
    if (!g_pal)
        return true;
    if (g_vblank_handle < 0)
        return false;
    g_pal_frame_pending = true;
    return g_pal_pacer.begin(g_vblank_ticks);
}

bool finish_paced_frame() {
    if (!g_pal_frame_pending)
        return false;
    g_pal_frame_pending = false;
    gex::PerfWaitScope wait_scope;
    const int old = irq_disable();
    while (g_pal_pacer.waiting(g_vblank_ticks)) {
        if (genwait_wait(&g_vblank_wait_obj, "gex_pal_frame", 50, nullptr) < 0) {
            g_pal_pacer = {};
            irq_restore(old);
            std::fputs("[GEX DC] PAL frame wait timed out\n", stderr);
            return false;
        }
    }
    irq_restore(old);
    return true;
}

} // namespace gex::dc

std::uint32_t gex_milliseconds() {
    if (g_pal || g_vblank_handle < 0)
        return static_cast<std::uint32_t>(timer_ms_gettime64());
    // Keep the inexpensive VBlank-derived clock in the existing 60 Hz path.
    const std::uint32_t ticks = g_vblank_ticks;
    return static_cast<std::uint32_t>((static_cast<std::uint64_t>(ticks) * 1000u) / 60u);
}

std::uint32_t gex_worker_milliseconds() {
    return gex_milliseconds();
}

void gex_sleep(std::uint32_t milliseconds) {
    gex::dc::FrameWorkScope profile{gex::dc::FrameWork::sleep};
    if (milliseconds == 0)
        thd_pass();
    else
        thd_sleep(static_cast<int>(milliseconds));
}

void gex_debug_break() {
    std::abort();
}
