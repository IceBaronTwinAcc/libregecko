#include "gex/engine/perf_overlay.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include "gex/platform/renderer.h"
#ifdef __DREAMCAST__
#include "gex/platform/dreamcast_video.h"
#endif

// --- update_timer ---
extern "C" {

extern int gTimerCurrentFrameCount;
extern int gCelDrawDirectHalfStepPresented;
int UpdateTimer(void) {
#ifdef __DREAMCAST__
    if (gex::dc::finish_paced_frame()) {
        gCelDrawDirectHalfStepPresented = 0;
        gTimerCurrentFrameCount = gex_milliseconds();
        return 1;
    }
#endif
    int currentTime;
    int scheduleLateness;
    currentTime = gex_milliseconds();
    if (gCelDrawDirectHalfStepPresented) {
        gCelDrawDirectHalfStepPresented = 0;
        if (gex_renderer_paces_game_ticks()) {
            gTimerCurrentFrameCount = currentTime;
            return 1;
        }
    }
    if (!gTimerCurrentFrameCount) {
        gTimerCurrentFrameCount = currentTime;
        return 1;
    }
    gTimerCurrentFrameCount += 33;
    scheduleLateness = currentTime - gTimerCurrentFrameCount;
    if (scheduleLateness >= 333 || (gex_renderer_uses_direct_submission() && scheduleLateness >= 33)) {
        gTimerCurrentFrameCount = currentTime;
        return 1;
    }
    if (scheduleLateness >= 0)
        return scheduleLateness < 33;
    {
        gex::PerfWaitScope wait_scope;
        gex_wait_until(static_cast<std::uint32_t>(gTimerCurrentFrameCount));
    }
    return 1;
}
}
