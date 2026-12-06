#include "gex/engine/render_api.h"
#include "gex/game/globals.h"
#include "gex/engine/debug.h"
#include "gex/game/level_entry.h"
#include "gex/game/object_intro.h"

#include "gex/engine/globals.h"
#include "gex/engine/archive_api.h"
#include "gex/engine/audio_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
#ifdef __EMSCRIPTEN__
#include "gex/platform/timer.h"
#endif

extern "C" {

extern int gLevelM1ExitLevelStateValueSlot2;
extern int gLevelM1ExitLevelStateValueSlot3;
void gex_mark_bonus_level_visited(int);
extern char kStrLevelRuntimeExitLevel[];
extern char kStrLevelRuntimeMaxCels[];
extern int gLevelExitTransitionMode;
extern int gLevelExitTransitionFrame;

int voice_poll_load_completion(void);
void VFX_Reset(void);
int IDL_Resolve(void);
void input_clear_controller_playback_state(int);
void input_restore_saved_bindings(void);

void GOB_FreeAllObjects(void);
void music_stop_unless_level_reuses_track(int);
void game_run_game_over_sequence(void);
void GFX_Fade(int, int, int, int, int, int, int);
void pal_wait_for_fade(void);
void graphics_prepare_background_packets(unsigned int);
void M1_ExitLevel(void *level) {
    int i;
    gBlockAnims = static_cast<gex::LevelState *>(level);
    if (gGameMainLoopState)
        return;
    if (!gLevelM1ExitLevelStateFlag) {
        if (gLevelStartDoorId <= 0 || gCurrentLevelIndex != gLevelLoadedLevelIndex) {
            while (!voice_poll_load_completion())
                ;
            while (!VFX_VoiceFinished()) {
#ifdef __EMSCRIPTEN__
                gex_sleep(1);
#endif
            }
            VFX_Reset();
            VSIT_UnforceVoiceSituation();
            while (!IDL_Resolve())
                ;
            IDL_Free();
        }
        if (gDemoShowing) {
            gDemoShowing = 0;
            gLevelTransitionRequested = 1;
            input_clear_controller_playback_state(0);
            input_restore_saved_bindings();
            gCurrentLevelIndex = 0x3f;
            gLevelTransitionRequested = 1;
        }
        if ((gLevelStartDoorId <= 0 || gCurrentLevelIndex != gLevelLoadedLevelIndex) && gLevelSelectReturnRequested) {
            gGameLevelFlowState = 0;
            gLevelTransitionRequested = 1;
            gLevelLoadedLevelIndex = 1000;
            gCurrentLevelIndex = gTransitionLevelId;
        }
        if (gCurrentLevelIsBonus) {
            if (!gLevelCompletionState) {
                gCurrentLevelIndex = gLevelM1ExitLevelStateValue;
                gLevelStartDoorId = gLevelM1ExitLevelStateValueSlot2;
            }
            gCurrentLevelIsBonus = 0;
        } else if (gLevelEntryMetadataTable[gCurrentLevelIndex].info & 0x80) {
            gCurrentLevelIsBonus = 1;
            gLevelM1ExitLevelStateValue = gTransitionLevelId;
            gLevelM1ExitLevelStateValueSlot2 = gLevelM1ExitLevelStateValueSlot3;
            gex_mark_bonus_level_visited(gCurrentLevelIndex);
        }
    }
    TracePrintf_Debug(reinterpret_cast<const char *>(kStrLevelRuntimeExitLevel));
    TracePrintf_Debug(reinterpret_cast<const char *>(kStrLevelRuntimeMaxCels), gLevelExitTransitionFrame,
                      gLevelExitTransitionMode);
    GOB_FreeAllObjects();
    if (gObjectIntroTrackerCount) {
        for (i = gObjectIntroTrackerCount - 1; i >= 0; i--)
            free_memory(M1_ObjectIntroTrackerTable[i]);
        free_memory(M1_ObjectIntroTrackerTable);
    }
    if ((!gLevelM1ExitLevelStateFlag && gLevelStartDoorId <= 0) || gCurrentLevelIndex != gLevelLoadedLevelIndex)
        music_stop_unless_level_reuses_track(0);
    switch (gLevelTransitionRequested) {
    default:
        gex_renderer_end_level_frame();
        game_run_game_over_sequence();
        break;
    case 1:
        GFX_Fade(10, 0, 0, 0, 0, 0, 0);
        pal_wait_for_fade();
        break;
    case 3:
        break;
    }
    gex_renderer_end_level_frame();
    graphics_prepare_background_packets(1);
    if (!gLevelM1ExitLevelStateFlag && !(gLevelEntryMetadataTable[gTransitionLevelId].info & 0x20))
        gCurrentLevelId = gTransitionLevelId;
    if (gLevelCompletionState)
        gLevelCompletionState = 0;
}
}