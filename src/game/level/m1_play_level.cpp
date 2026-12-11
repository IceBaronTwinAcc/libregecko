#include "gex/game/globals.h"
#include "gex/engine/debug.h"
#include "gex/engine/render_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object_storage.h"
#include "gex/game/player_api.h"
/* terminal ordering probe: retained full source is unchanged except expression operands are loaded target-first */
#include <cstdint>
#include "gex/game/input_record.h"
#include "gex/game/object_intro.h"
#include "gex/game/level_blocks.h"
#include "gex/engine/terrain_tiles.h"
#include "gex/engine/native_lists.h"
#include "gex/game/object.h"
#include "gex/game/string_resources.h"
#include "gex/game/object_api.h"
#include "gex/game/pause_menu.h"
#include "gex/game/save.h"
#include "gex/engine/audio_api.h"
typedef void (*GobFunc)(GXObject *);

extern "C" {

extern void (*gLevelObjectUpdateCallback)(GXObject *);
extern void (*gLevelObjectDrawCallback)(GXObject *);
extern char kStrLevelRuntimeIntroObjects[], kStrLevelRuntimeProcessBlockAnims[], kStrLevelRuntimeProcessTileAnims[],
    kStrLevelRuntimeProcessObjects[], kStrLevelRuntimeProcessCollisions[], kStrLevelRuntimeSetScrollPosition[],
    kStrLevelRuntimeDrawTiles[], kStrLevelRuntimeDrawObjectsMid[], kStrLevelRuntimeDrawObjectsHi[];
extern int gLevelPlaybackPreviousFrameTime;

void GFX_Fade(int, int, int, int, int, int, int);
void GXINP_ReadPads(void);
void VFX_Update(void);
void GOB_DoIt(GXObject *);
void GOB_DrawList(GXObject *);
void CheckInputCodes(void);
void CLD_ProcessCollisions(void);
void CAMERA_UpdateFollow(void);
void camera_apply_scroll_and_clamp(void);
void RM_LinkLoPriCels(void);
void RM_LinkHiPriCels(void);
void camera_restore_scroll_origin(void);
void player_handle_special_transition_input_and_contacts(void);
void ProcessPaused(GXObject *);
int video_get_frame_timing_value(void);
int TXT_PixelLength(char *);
void TXT_DrawPrintFP(int, int, const char *, ...);
void graphics_step_color_transition(void);
int UpdateTimer(void);
void CEL_DrawCels(int);
int CEL_PresentInterpolatedHalfStep(void);
void pause_capture_backdrop(void);
void input_restore_saved_bindings(void);
void graphics_request_redraw(int);
void input_pump_while_game_frozen(void);
void graphics_terminate_draw_lists(void);
void level_prepare_transition_backdrop(void);
int ReadControllerNoPlayback(int);
int M1_PlayLevel(gex::LevelState *currentLevel) {
    int i;
    GobFunc playerDoItCallback;
    int redrawRequested;
    int viewportWidthFixed = 0x1400000;
    gBlockAnims = currentLevel;
    if (gLevelPlaybackFrameTimer) {
        gLevelPlaybackFrameTimer = 0;
        if (gLevelOb229StateFlag != 1)
            GFX_Fade(8, 0, 255, 0, 255, 0, 255);
    }
    if (gLevelCompletionState) {
        if (!gLevelM1ExitLevelStateFlag && (gCurrentLevelIndex < 63 || gCurrentLevelIndex > 69)) {
            gCurrentLevelIndex = 63;
            gLevelTransitionRequested = 1;
        } else
            gLevelCompletionState = 0;
    }
    GXINP_ReadPads();
    if (!gLevelM1ExitLevelStateFlag)
        VFX_Update();
    gLevelObjectUpdateCallback = GOB_DoIt;
    gLevelObjectDrawCallback = GOB_DrawList;
    TracePrintf_Debug(reinterpret_cast<const char *>(kStrLevelRuntimeIntroObjects));
    i = 0;
    if (!gGameWorldFreezeCount && !gLevelIntroObjectsSuppressed && gObjectIntroTrackerCount > 0) {
        int offset = 0;
        do {
            OBI_IntroduceObjects(M1_ObjectIntroTrackerTable[offset], gCameraXPosition, gCameraYPosition, 0);
            offset++;
            i++;
        } while (gObjectIntroTrackerCount > i);
    }
    if (!gLevelPlayerFaceSupportTransitionsStateFlag) {
        TracePrintf_Debug(reinterpret_cast<const char *>(kStrLevelRuntimeProcessBlockAnims));
        M1_ProcessBlockAnims(gBlockAnims);
        TracePrintf_Debug(reinterpret_cast<const char *>(kStrLevelRuntimeProcessTileAnims));
        M1_ProcessTileAnims(gBlockAnims);
    }
    TracePrintf_Debug(reinterpret_cast<const char *>(kStrLevelRuntimeProcessObjects));
    CheckInputCodes();
    if (!gGameWorldFreezeCount) {
        if (gPlayerObject) {
            playerDoItCallback = gPlayerObject->doit_fn<GobFunc>();
            gPlayerObject->gob_doit = nullptr;
        }
        gLevelObjectUpdateCallback(static_cast<GXObject *>(gex::list_pointer(&gLevelObjectLists[0], 0)));
        gLevelObjectUpdateCallback(static_cast<GXObject *>(gex::list_pointer(&gLevelObjectLists[1], 0)));
        gLevelObjectUpdateCallback(static_cast<GXObject *>(gex::list_pointer(&gLevelObjectLists[2], 0)));
        gLevelObjectUpdateCallback(static_cast<GXObject *>(gex::list_pointer(&gLevelObjectLists[3], 0)));
        gLevelObjectUpdateCallback(static_cast<GXObject *>(gex::list_pointer(&gLevelObjectLists[4], 0)));
        gLevelObjectUpdateCallback(static_cast<GXObject *>(gex::list_pointer(&gLevelObjectLists[5], 0)));
        gLevelObjectUpdateCallback(static_cast<GXObject *>(gex::list_pointer(&gLevelObjectLists[6], 0)));
        gLevelObjectUpdateCallback(static_cast<GXObject *>(gex::list_pointer(&gLevelObjectLists[7], 0)));
        gLevelObjectUpdateCallback(static_cast<GXObject *>(gex::list_pointer(&gLevelObjectLists[8], 0)));
        if (gPlayerObject) {
            gPlayerObject->set_doit_fn(playerDoItCallback);
            playerDoItCallback(gPlayerObject);
        }
        TracePrintf_Debug(reinterpret_cast<const char *>(kStrLevelRuntimeProcessCollisions));
        CLD_ProcessCollisions();
        TracePrintf_Debug(reinterpret_cast<const char *>(kStrLevelRuntimeSetScrollPosition));
        CAMERA_UpdateFollow();
        gLevelObjectUpdateCallback(static_cast<GXObject *>(gex::list_pointer(&gLevelObjectLists[9], 0)));
        camera_apply_scroll_and_clamp();
    }
    gCameraPreviousFrameXPosition = gLevelM1PlayLevelStateFlag >> 16;
    gGraphicsTilesStateFlagSlot3 = gLevelM1PlayLevelStateFlagSlot3 >> 16;
    gLevelM1PlayLevelStateFlag = gCameraXPosition & 0xffff0000;
    gLevelM1PlayLevelStateFlagSlot3 = gCameraYPosition & 0xffff0000;
    if (gLevelM1PlayLevelStateFlag < 0)
        gLevelM1PlayLevelStateFlag = 0;
    if (gLevelM1PlayLevelStateFlagSlot3 < 0)
        gLevelM1PlayLevelStateFlagSlot3 = 0;
    if (gex::map_width(*gBlockAnims) - viewportWidthFixed <= gLevelM1PlayLevelStateFlag)
        gLevelM1PlayLevelStateFlag = gex::map_width(*gBlockAnims) - viewportWidthFixed - 0x10000;
    if (gex::map_height(*gBlockAnims) - 0xf00000 <= gLevelM1PlayLevelStateFlagSlot3)
        gLevelM1PlayLevelStateFlagSlot3 = gex::map_height(*gBlockAnims) - 0xf10000;
    gCameraPreviousFrameXPosition = ((gLevelM1PlayLevelStateFlag >> 16) - gCameraPreviousFrameXPosition) / 2;
    gGraphicsTilesStateFlagSlot3 = ((gLevelM1PlayLevelStateFlagSlot3 >> 16) - gGraphicsTilesStateFlagSlot3) / 2;
    if (gLevelOb259StateFlag) {
        gLevelOb259Counter = gLevelM1PlayLevelStateFlag;
        gLevelM1PlayLevelStateFlagSlot2 = gLevelM1PlayLevelStateFlagSlot3;
    }
    const int mapWidthFixed = gex::map_width(*gBlockAnims);
    int minCamXFixed = 0;
    int maxCamXFixed = mapWidthFixed;
    if (gGraphicsFramebufferWidth > 320) {
        const int baseCamX = gGameWorldFreezeCount ? gCameraXPosition : gCameraPreviousXPosition;
        const int baseCamY = gGameWorldFreezeCount ? gCameraYPosition : gLevelCameraStateValue;
        for (auto *obj = static_cast<GXObject *>(gex::list_pointer(&gLevelObjectLists[9], 0));
             obj && gex::list_pointer(obj, 0) != nullptr;
             obj = static_cast<GXObject *>(gex::list_pointer(obj, 0))) {
            if ((obj->gob_flags & 0x100000) != 0 || obj->gob_type != 206)
                continue;
            const int dy = obj->gob_ypos - baseCamY;
            if (dy < 0 || dy >= 0xf00000)
                continue;
            if (obj->gob_work0 == 0) {
                if (obj->gob_xpos <= baseCamX && obj->gob_xpos > minCamXFixed)
                    minCamXFixed = obj->gob_xpos;
            } else if (obj->gob_work0 == 1) {
                if (obj->gob_xpos >= baseCamX + viewportWidthFixed && obj->gob_xpos < maxCamXFixed)
                    maxCamXFixed = obj->gob_xpos;
            }
        }
    }
    gex_renderer_begin_level_frame(mapWidthFixed, gLevelM1PlayLevelStateFlag, minCamXFixed, maxCamXFixed);
    if (gLevelObjectDrawingEnabled && !gLevelPlayerFaceSupportTransitionsStateFlag) {
        gLevelObjectDrawCallback(static_cast<GXObject *>(gex::list_pointer(&gLevelObjectLists[0], 0)));
        gLevelObjectDrawCallback(static_cast<GXObject *>(gex::list_pointer(&gLevelObjectLists[1], 0)));
    }
    TracePrintf_Debug(reinterpret_cast<const char *>(kStrLevelRuntimeDrawTiles));
    if (!gLevelTileDrawingSuppressed && !gLevelPlayerFaceSupportTransitionsStateFlag) {
        RM_DrawTiles(gBlockAnims, gLevelM1PlayLevelStateFlag, gLevelM1PlayLevelStateFlagSlot3);
        RM_LinkLoPriCels();
    }
    TracePrintf_Debug(reinterpret_cast<const char *>(kStrLevelRuntimeDrawObjectsMid));
    if (gLevelObjectDrawingEnabled && !gLevelPlayerFaceSupportTransitionsStateFlag) {
        gLevelObjectDrawCallback(static_cast<GXObject *>(gex::list_pointer(&gLevelObjectLists[2], 0)));
        gLevelObjectDrawCallback(static_cast<GXObject *>(gex::list_pointer(&gLevelObjectLists[3], 0)));
        gLevelObjectDrawCallback(static_cast<GXObject *>(gex::list_pointer(&gLevelObjectLists[4], 0)));
        gLevelObjectDrawCallback(static_cast<GXObject *>(gex::list_pointer(&gLevelObjectLists[5], 0)));
        gLevelObjectDrawCallback(static_cast<GXObject *>(gex::list_pointer(&gLevelObjectLists[6], 0)));
        gLevelObjectDrawCallback(static_cast<GXObject *>(gex::list_pointer(&gLevelObjectLists[7], 0)));
    }
    if (!gLevelTileDrawingSuppressed && !gLevelPlayerFaceSupportTransitionsStateFlag)
        RM_LinkHiPriCels();
    TracePrintf_Debug(reinterpret_cast<const char *>(kStrLevelRuntimeDrawObjectsHi));
    if (gLevelObjectDrawingEnabled && !gLevelPlayerFaceSupportTransitionsStateFlag) {
        gLevelObjectDrawCallback(static_cast<GXObject *>(gex::list_pointer(&gLevelObjectLists[8], 0)));
        gLevelObjectDrawCallback(static_cast<GXObject *>(gex::list_pointer(&gLevelObjectLists[9], 0)));
    }
    camera_restore_scroll_origin();
    if (gPlayerObject && !gLevelM1EnterLevelStateFlag)
        player_handle_special_transition_input_and_contacts();
    if (gGameWorldFreezeCount && !gLevelM1EnterLevelStateFlag && gLevelPlayerFaceSupportTransitionsStateFlag)
        ProcessPaused(gPlayerObject);
    gLevelPlaybackPreviousFrameTime = video_get_frame_timing_value();
    if (gDemoShowing && (gGameFrameCounter & 0x10)) {
        TXT_DrawPrintFP((viewportWidthFixed / 2) - TXT_PixelLength(STRING_DEMO) / 2, 0x500000, STRING_DEMO);
        TXT_DrawPrintFP((viewportWidthFixed / 2) - TXT_PixelLength(STRING_PRESSJUMPTOSTART) / 2, 0x640000,
                        STRING_PRESSJUMPTOSTART);
    }
    graphics_step_color_transition();
    CEL_PresentInterpolatedHalfStep();
    redrawRequested = UpdateTimer();
    redrawRequested |= gGraphicsRedrawRequested;
    CEL_DrawCels(redrawRequested);
    if (gGraphicsRedrawRequested == 1 && gMusicPlaybackPaused) {
        graphics_request_redraw(redrawRequested);
        const auto result = gex::menu::run_pause_menu();
        if (result == gex::menu::PauseResult::Quit)
            gGameMainLoopState = 2;
        if (gGameMainLoopState)
            return 0;
        if (result == gex::menu::PauseResult::Title) {
            gex_save_set_active_slot(-1);
            if (gLevelM1EnterLevelStateFlag)
                input_restore_saved_bindings();
            gLevelSelectReturnRequested = 0;
            gCurrentLevelIsBonus = 0;
            gLevelCompletionState = 0;
            gLevelStartDoorId = 0;
            gCurrentLevelIndex = gTransitionLevelId = 63;
            gLevelTransitionRequested = 3;
            return 0;
        }
    } else {
        if (gGraphicsRedrawRequested == 1) {
            pause_capture_backdrop();
            gGraphicsRedrawRequested++;
        }
        graphics_request_redraw(redrawRequested);
        input_pump_while_game_frozen();
    }
    if (!gLevelDrawListsKeepAlive)
        graphics_terminate_draw_lists();
    if (!gGameWorldFreezeCount)
        gGameFrameCounter++;
    level_prepare_transition_backdrop();
    if (!gLevelM1ExitLevelStateFlag && gDemoShowing &&
        (ReadControllerNoPlayback(0) || !gInputRecords->playback.playing)) {
        gCurrentLevelIndex = 63;
        gLevelTransitionRequested = 1;
    }
    if ((gLevelExitRequested || gTransitionLevelId == gCurrentLevelIndex) &&
        gGameLevelFlowState == gLevelPlaybackPreviousFlowState)
        return 1;
    return 0;
}
}