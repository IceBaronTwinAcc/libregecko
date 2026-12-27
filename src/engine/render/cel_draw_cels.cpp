#include "gex/engine/perf_overlay.h"
#include "gex/engine/render_api.h"
#include "gex/game/settings.h"
#include "gex/platform/fs.h"
#include "gex/platform/renderer.h"
#include "gex/platform/timer.h"
#ifdef __DREAMCAST__
#include "gex/platform/dreamcast_video.h"
#endif

namespace {
bool gex_60hz_enabled() {
    return gex_settings_framerate_60() != 0;
}

int gCelDrawUseFullStepNext = 0;
unsigned gCelDrawPacePhase = 0;
} // namespace

extern "C" {

extern unsigned char gCelDrawPreviousBufferIndex;
extern unsigned char gGraphicsCurrentCelBufferIndex;
extern int gTimerCurrentFrameCount;
int gCelDrawDirectHalfStepPresented = 0;
int gCelDrawInHalfStep = 0;

void GFX_Flush(void);

int CEL_PresentInterpolatedHalfStep(void) {
    gCelDrawUseFullStepNext = 0;
    gCelDrawDirectHalfStepPresented = 0;
#ifdef __DREAMCAST__
    if (!gex::dc::begin_paced_frame())
        return 0;
#endif
    if (!gex_60hz_enabled())
        return 0;
    const bool direct = gex_renderer_uses_direct_submission();
    if (!direct && (gGraphicsFrameRedrawPending == 0 || gGraphicsRedrawRequested != 0 ||
                    gGraphicsFlushSuppressed != 0 || gTimerCurrentFrameCount == 0))
        return 0;
    if (direct && (gGraphicsRedrawRequested != 0 || gGraphicsFlushSuppressed != 0 || gTimerCurrentFrameCount == 0))
        return 0;

    if (direct && gex_renderer_paces_game_ticks()) {
        // Direct VSync-paced backends (e.g. Dreamcast PVR) pace half-step and full-step
        // submissions directly on hardware VBlank. PAL schedules the available half-steps above.
        // Never software-sleep right up to the VBlank edge or skip half-steps on timer drift,
        // which otherwise phase-locks the loop at 30 FPS after a single frame hitch.
        submit_vram_uploads();
        const int presented = gex_renderer_present_half_step();
        gCelDrawDirectHalfStepPresented = presented ? 1 : 0;
        return presented;
    }

    // 33, 33, 34 ms per 30 Hz tick -> exact 100 ms / 3 ticks = 60.000 Hz presentation.
    const int phaseBonus = (gCelDrawPacePhase == 2) ? 1 : 0;
    const int midpoint = gTimerCurrentFrameCount + 16 + phaseBonus;
    gCelDrawPacePhase = (gCelDrawPacePhase + 1) % 3;
    if (phaseBonus)
        gTimerCurrentFrameCount += 1;

    // Skip the half-step subframe only if we are genuinely well past the midpoint
    // (not merely +1 ms from 60 Hz vblank tick quantization, e.g. 50 ms vs 49 ms).
    if (static_cast<int>(gex_milliseconds()) - midpoint >= 8)
        return 0;

    submit_vram_uploads();
    if (!direct) {
        *gGraphicsGraphicsQueueSpriteDrawPacketsTable |= 0xffffff;
        gex_renderer_submit_packets(gCelDrawBuffers[gCelDrawBufferIndex]);
    }

    {
        gex::PerfWaitScope wait_scope;
        gex_wait_until(static_cast<std::uint32_t>(midpoint));
    }

    gCelDrawInHalfStep = 1;
    int presented = 1;
    if (direct)
        presented = gex_renderer_present_half_step();
    else
        GFX_Flush();
    gCelDrawInHalfStep = 0;
    gCelDrawUseFullStepNext = presented ? 1 : 0;
    return presented;
}

void CEL_DrawCels(int drawTilePackets) {
    submit_vram_uploads();
    const bool direct = gex_renderer_uses_direct_submission();
    if (!direct)
        *gGraphicsGraphicsQueueSpriteDrawPacketsTable |= 0xffffff;
    if (gGraphicsFrameRedrawPending != 0) {
        gGraphicsCelDrawBufferPointer = gCelDrawBuffers + gCelDrawBufferIndex;
        if (drawTilePackets != 0 && !direct) {
            if (gCelDrawUseFullStepNext)
                gex_renderer_submit_packets_full_step(*gGraphicsCelDrawBufferPointer);
            else
                gex_renderer_submit_packets(*gGraphicsCelDrawBufferPointer);
        }
        gCelDrawPreviousBufferIndex = gGraphicsCurrentCelBufferIndex;
        gCelDrawBufferIndex = gCelDrawBufferIndex ^ 1;
    }
    gCelDrawUseFullStepNext = 0;
    gGraphicsCurrentCelBufferIndex = 1;
    gGraphicsFrameRedrawPending = 0;
    gGraphicsGraphicsQueueSpriteDrawPacketsTable = gCelDrawBuffers + gCelDrawBufferIndex;
    *gGraphicsGraphicsQueueSpriteDrawPacketsTable &= 0xffffff;
    gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag = 0;
    if (direct) {
        if (drawTilePackets != 0)
            gex_renderer_begin_frame();
        // Defer opening the next frame until its first draw, after this frame can present.
        gex::detail::end_direct_frame();
    }
}
}
