#include "gex/engine/perf_overlay.h"
#include "gex/engine/render_api.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include "gex/platform/renderer.h"
#ifdef __DREAMCAST__
#include "gex/platform/dreamcast_video.h"
#endif

extern "C" {
extern int gTimerCurrentFrameCount;
extern int gCelDrawDirectHalfStepPresented;
}

namespace {
unsigned pace_phase;
std::uint32_t scheduled_frame;

void reset_schedule(std::uint32_t now) {
    gTimerCurrentFrameCount = static_cast<std::int32_t>(now);
    scheduled_frame = now;
    pace_phase = 0;
}

void sync_schedule() {
    if (scheduled_frame != static_cast<std::uint32_t>(gTimerCurrentFrameCount))
        reset_schedule(static_cast<std::uint32_t>(gTimerCurrentFrameCount));
}
} // namespace

extern "C" std::uint32_t gex_frame_midpoint(void) {
    sync_schedule();
    return scheduled_frame + (pace_phase == 2 ? 17u : 16u);
}

// --- update_timer ---
extern "C" {
int UpdateTimer(void) {
#ifdef __DREAMCAST__
    if (gex::dc::finish_paced_frame()) {
        gCelDrawDirectHalfStepPresented = 0;
        reset_schedule(gex_milliseconds());
        return 1;
    }
#endif
    const auto currentTime = gex_milliseconds();
    const bool direct_half_step = gCelDrawDirectHalfStepPresented != 0;
    if (direct_half_step) {
        gCelDrawDirectHalfStepPresented = 0;
        if (gex_renderer_paces_game_ticks()) {
            reset_schedule(currentTime);
            return 1;
        }
    }
    if (!gTimerCurrentFrameCount) {
        reset_schedule(currentTime);
        return 1;
    }
    sync_schedule();
    // Keep 30 Hz exact even when midpoint rendering is disabled, frozen or skipped.
    scheduled_frame += pace_phase == 2 ? 34u : 33u;
    pace_phase = (pace_phase + 1) % 3;
    gTimerCurrentFrameCount = static_cast<std::int32_t>(scheduled_frame);
    const auto scheduleLateness = static_cast<std::int32_t>(currentTime - scheduled_frame);
    if (scheduleLateness >= 333 || (gex_renderer_uses_direct_submission() && scheduleLateness >= 33)) {
        reset_schedule(currentTime);
        return 1;
    }
    if (scheduleLateness >= 0)
        return scheduleLateness < 33;
    if (direct_half_step)
        if (auto *renderer = gex::active_renderer(); renderer && renderer->set_full_step_deadline(scheduled_frame))
            return 1;
    {
        gex::PerfWaitScope wait_scope;
        gex_wait_until(static_cast<std::uint32_t>(gTimerCurrentFrameCount));
    }
    return 1;
}
}
