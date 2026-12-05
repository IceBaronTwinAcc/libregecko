#include "gex/engine/audio_api.h"
#include "gex/engine/render_api.h"
#include "gex/platform/renderer.h"

extern "C" {

void video_apply_display_mode(int);
void video_resume_avi();
void music_clear_stream_wait_flag();
void game_clear_freeze_state();

void GamePause() {
    if (gGameIsPaused)
        return;
    if (gVideoAviWindowHandle) {
        if (gVideoCooperativeModeState == 1)
            video_apply_display_mode(2);
        video_resume_avi();
        gGameIsPaused = 1;
        return;
    }
    gex_renderer_clear_framebuffer();
    if (gVideoCooperativeModeState == 1)
        video_apply_display_mode(2);
    music_clear_stream_wait_flag();
    game_clear_freeze_state();
    gGameIsPaused = 1;
}
}
