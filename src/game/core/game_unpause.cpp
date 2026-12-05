#include "gex/engine/audio_api.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include "gex/game/level_state.h"
#include "gex/engine/render_api.h"
#include "gex/game/globals.h"

extern "C" {

extern "C" int video_pause_avi_impl();
extern "C" int video_apply_display_mode_impl(int);
extern "C" int game_wait_for_freeze_handshake_impl();
extern "C" void music_wait_for_stream_idle_impl();

extern "C" void game_unpause() {
    if (gGameIsPaused != 0 && gWindowErrorType == 0) {
        if (gVideoAviWindowHandle != 0) {
            video_pause_avi_impl();
            if (gVideoCooperativeModeState == 2) {
                video_apply_display_mode_impl(1);
            }
            gGameIsPaused = 0;
            return;
        }
        if (game_wait_for_freeze_handshake_impl() != 0) {
            music_wait_for_stream_idle_impl();
            if (gVideoCooperativeModeState == 2) {
                video_apply_display_mode_impl(1);
            }
            gGameIsPaused = 0;
        }
    }
}
}
