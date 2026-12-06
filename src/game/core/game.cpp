#include <cstdint>
#include "gex/engine/render_api.h"
#include "gex/game/globals.h"
#include "gex/game/level_api.h"
#include "gex/game/globals.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include "gex/game/level_state.h"

#include "gex/engine/audio_api.h"
#include "gex/engine/globals.h"
#include "gex/engine/level_api.h"
#include "gex/game/settings.h"

// --- game_clear_freeze_state ---
extern "C" {

extern "C" void game_clear_freeze_state(void) {
    gGraphicsRedrawRequested = 0;
}
}

// --- game_main ---
extern "C" {

extern char kStrLevelRuntimeAviGex002Avi[];
extern char kStrLevelRuntimeAviGex001Avi[];
extern char kStrLevelRuntimeAviGex000Avi[];
void graphics_reset_draw_packet_pool(void);
void DRAW_Init(void);
void gfx_initialize_render_surfaces(void);
void GXINP_InitPads(void);
bool video_post_avi_open_request(const char *, volatile int32_t *);
int INPUT_GetActiveKeys();
void CloseVideoWindow(void);
void GEX_Run(void);

int GameMain(int skipIntro) {
    volatile int32_t openingVideoStatus, completionVideoStatus, endingVideoStatus;
    gGameGameStateFlagSlot3 = 1;
    graphics_reset_draw_packet_pool();
    DRAW_Init();
    gfx_initialize_render_surfaces();
    gLevelSelectScreenIndex = 0;
    gLevelHelpBoxDisplayMode = 0;
    gex_settings_init();
    gex_settings_apply_audio();
    GXINP_InitPads();
    if (skipIntro != 0)
        gLevelFlowControllerState = 2;
    while (gGameMainLoopState < 2) {
        if (gGameMainLoopState == 1) {
            gGameMainLoopState = 0;
            gLevelFlowControllerState = 2;
        }
        switch (gLevelFlowControllerState) {
        case 0: {
            if (gex_settings_company_logos_enabled()) {
                openingVideoStatus = 0;
                const bool queued_local_c =
                    video_post_avi_open_request(kStrLevelRuntimeAviGex000Avi, &openingVideoStatus);
                while (queued_local_c && openingVideoStatus == 0 && gGameMainLoopState == 0) {
                    gex_sleep(0);
                    if (INPUT_GetActiveKeys() != 0 && gGameIsPaused != 0)
                        CloseVideoWindow();
                }
            }
            gLevelFlowControllerState = 1;
            break;
        }
        case 1:
            if (gLevelCompletionState == 0 && gex_settings_intro_enabled()) {
                completionVideoStatus = 0;
                const bool queued_local_8 =
                    video_post_avi_open_request(kStrLevelRuntimeAviGex001Avi, &completionVideoStatus);
                while (queued_local_8 && completionVideoStatus == 0 && gGameMainLoopState == 0) {
                    gex_sleep(0);
                    if (INPUT_GetActiveKeys() != 0 && gGameIsPaused != 0)
                        CloseVideoWindow();
                }
            }
            gLevelCompletionState = 0;
            gLevelFlowControllerState = 2;
            break;
        case 2:
            gCurrentLevelIndex = 63;
            gGameLevelFlowState = 1;
            GEX_Run();
            gCurrentLevelIndex = 63;
            gGameLevelFlowState = 1;
            break;
        case 3:
            gLevelFlowControllerState = 2;
            break;
        case 5: {
            if (gex_settings_intro_enabled()) {
                endingVideoStatus = 0;
                const bool queued_local_4 =
                    video_post_avi_open_request(kStrLevelRuntimeAviGex002Avi, &endingVideoStatus);
                while (queued_local_4 && endingVideoStatus == 0 && gGameMainLoopState == 0) {
                    gex_sleep(100);
                    if (INPUT_GetActiveKeys() != 0 && gGameIsPaused != 0)
                        CloseVideoWindow();
                }
            }
            gLevelFlowControllerState = 6;
            break;
        }
        case 6:
            gGameLevelFlowState = 4;
            GEX_Run();
            break;
        }
    }
    gGameGameStateFlagSlot3 = 0;
    return 0;
}
}

// --- game_run_game_over_sequence ---
extern "C" {
void M1_FreeLevel(void);
void level_load_if_unloaded(void);
int video_get_frame_timing_value(void);
void graphics_generate_tv_static(void);
void graphics_prepare_background_packets(int);
void graphics_request_redraw(int);
void CEL_DrawCels(int);
void game_over_close_tv_static_vertically(void);
void main_loop_input_dispatch(void);
void GFX_Fade(int, int, int, int, int, int, int);
void pal_wait_for_fade(void);
int UpdateTimer(void);

void game_run_game_over_sequence(void) {
    if (!gPlayerExtraLifeCount) {
        gCurrentLevelIndex = 0x42;
        M1_FreeLevel();
        level_load_if_unloaded();
        if (M1_StreamLevel(gBlockAnims) == 0) {
            do {
                video_get_frame_timing_value();
                graphics_generate_tv_static();
                graphics_prepare_background_packets(0);
                UpdateTimer();
                graphics_request_redraw(1);
                CEL_DrawCels(1);
            } while (M1_StreamLevel(gBlockAnims) == 0);
        }
    } else {
        M1_FreeLevel();
        level_load_if_unloaded();
        M1_StreamLevel(gBlockAnims);
        game_over_close_tv_static_vertically();
        M1_StreamLevel(gBlockAnims);
        main_loop_input_dispatch();
        M1_StreamLevel(gBlockAnims);
        GFX_Fade(6, 0, 0, 0, 0, 0, 0);
        pal_wait_for_fade();
        graphics_prepare_background_packets(1);
    }
}
}

// --- game_run_noop_hook ---
extern "C" {
extern "C" void game_run_noop_hook() {}
}
