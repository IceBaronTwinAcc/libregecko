#include "gex/platform/timer.h"
#include "gex/platform/fs.h"

// --- update_timer ---
extern "C" {

extern int gTimerCurrentFrameCount;
int UpdateTimer(void) {
    int currentTime;
    int scheduleLateness;
    currentTime = gex_milliseconds();
    if (!gTimerCurrentFrameCount) {
        gTimerCurrentFrameCount = currentTime;
        return 1;
    }
    gTimerCurrentFrameCount += 33;
    scheduleLateness = currentTime - gTimerCurrentFrameCount;
    if (scheduleLateness >= 333) {
        gTimerCurrentFrameCount = currentTime;
        return 1;
    }
    if (scheduleLateness >= 0)
        return scheduleLateness < 33;
    while (currentTime < gTimerCurrentFrameCount) {
        gex_sleep(0);
        currentTime = gex_milliseconds();
    }
    return 1;
}
}
