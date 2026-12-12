#include "gex/engine/perf_overlay.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include "gex/platform/renderer.h"

// --- update_timer ---
extern "C" {

extern int gTimerCurrentFrameCount;
extern int gCelDrawDirectHalfStepPresented;
int UpdateTimer(void) {
    int currentTime;
    int scheduleLateness;
    currentTime = gex_milliseconds();
    if (gCelDrawDirectHalfStepPresented) {
        gCelDrawDirectHalfStepPresented = 0;
        gTimerCurrentFrameCount = currentTime;
        return 1;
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
        while (currentTime < gTimerCurrentFrameCount) {
            gex_sleep(0);
            currentTime = gex_milliseconds();
        }
    }
    return 1;
}
}
