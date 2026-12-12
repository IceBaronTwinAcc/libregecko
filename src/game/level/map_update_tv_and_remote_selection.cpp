#include "gex/game/globals.h"
#include "gex/game/input_record.h"
#include "gex/game/object.h"

#include "gex/engine/globals.h"
#include "gex/engine/audio_api.h"
#include "gex/engine/debug.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/player_api.h"
#include "gex/game/save.h"
#include "gex/game/settings.h"

extern "C" {

extern int gHasShownMapRemoteTutorial;

extern unsigned char gLevelPendingRemoteLabels[];

extern int gLevelAnimationFrame[];
extern int gLevelRemoteSelectionDirectionOffsets[];
extern char kStrLevelTvRemoteSelectionERRORCouldnTFindGxOnMap[];
extern char kStrLevelTvRemoteSelectionERRORRemoteIsNotForTvInT[];
unsigned int map_pop_pending_remote_reward(void);
int GEX_AdvanceFrameTowardTarget(GXObject *gob);
void HelpBoxNew(int x, int y, char *text, int kind);
GXObject *map_find_flagged_tv(void);
GXObject *GOB_FindFirstWithType(int type);
unsigned int map_count_available_tvs(void);
int map_get_tv_slot_number(GXObject *gob, int id);
int map_get_tv_slot_x_position(GXObject *gob, int id);
int map_advance_to_available_tv(int a, int b);
GXObject *RemoteFindWithLevel(int selectedLevel);
GXObject *map_find_other_hub_tv(void);
GXObject *map_find_remote_by_id(int selectedLevel);
void map_update_tv_and_remote_selection(GXObject *gob) {
    unsigned int pendingReward;
    GXObject *mapObject;
    int selectedLevel;
    GXObject *remote;
    switch (gob->gob_state) {
    case 0:
        pendingReward = map_pop_pending_remote_reward();
        if (pendingReward != 4) {
            if (pendingReward == 3) {
                if (!gTitleScreenCheatProcessed) {
                    if (gex_save_get_active_slot() >= 0)
                        gex_save_set_last_vhs_result(gex_save_commit_active());
                    else
                        gex_save_set_last_vhs_result(0);
                    gob->gob_work3 = 0xffc00000;
                    gob->gob_state = 6;
                    SND_PlaySoundNoPosition(0x48, 0xff);
                    mapObject = map_find_flagged_tv();
                    if (mapObject) {
                        gob->gob_xVel = (mapObject->gob_xpos - 0xa00000 + 19) / 20;
                        gob->gob_yVel = (mapObject->gob_ypos - 0x500000 + 19) / 20;
                    } else {
                        gob->gob_xVel = 0;
                        gob->gob_yVel = 0x20000;
                    }
                    gob->gob_xAccl = 0xa00000;
                    gob->gob_yAccl = 0x500000;
                    gob->gob_maxyVel = 0x10000;
                    gob->gob_maxxVel = 0x32;
                    return;
                }
            } else {
                mapObject = GOB_FindFirstWithType(0xdf);
                if (!mapObject)
                    assert_fail(reinterpret_cast<const char *>(kStrLevelTvRemoteSelectionERRORCouldnTFindGxOnMap));
                gob->gob_flashTime = (pendingReward & 0xffff00) >> 8;
                gLevelRemoteDiscoveryFlags[gob->gob_flashTime] = (pendingReward >> 24 & 0xf) + 1;
                gLevelRemoteCollectionFlags[gob->gob_flashTime] |= gLevelPendingRemoteLabels[pendingReward & 0xff];
                gex_save_commit_active();
                gob->gob_work3 = 0x180000;
                gob->gob_work7 = map_count_available_tvs();
                gLevelMapRemoteSelectionBusy = 1;
                gob->gob_state = 7;
                if (gob->gob_work0 != gob->gob_work3)
                    SND_PlaySoundNoPosition(0x48, 0xff);
                gob->gob_work2 = map_get_tv_slot_number(gob, gob->gob_flashTime);
                gob->gob_newState = mapObject->gob_xpos;
                gob->gob_oldContourDist = mapObject->gob_ypos;
                gob->gob_extra100[0] = map_get_tv_slot_x_position(gob, gob->gob_flashTime);
                gob->gob_extra100[1] = 0x4000;
                gob->gob_leftEdge = 0x14;
                gob->gob_extra100[2] = (gob->gob_extra100[0] - gob->gob_newState + 19) / 20;
                gob->gob_extra100[3] = (0x360000 - gob->gob_oldContourDist + 19) / 20;
                return;
            }
        } else {
            if (!reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padJustOnButtons.buttonC &&
                gInputCharacterCode != 9) {
                GEX_AdvanceFrameTowardTarget(gob);
                gLevelMapRemoteSelectionBusy = 0;
                if (gob->gob_work7 && static_cast<unsigned int>(gob->gob_work0) == 0xffc00000u &&
                    !gHasShownMapRemoteTutorial && gShowMapTutorials && gex_settings_hints_on_level_map()) {
                    gHasShownMapRemoteTutorial = 1;
                    HelpBoxNew(0xa00000, 0x6e0000, STRING_PRESSTAILWHIPTOTURNONATV, 1);
                }
                if (gCurrentLevelIndex == 0x37 && GetRemoteStatus(0x15))
                    gLevelRemoteCollectionFlags[52] |= 1;
            } else {
                gLevelMapRemoteSelectionBusy = 1;
                gob->gob_work3 = 0x180000;
                gob->gob_state = 1;
                SND_PlaySoundNoPosition(0x48, 0xff);
                return;
            }
        }
        break;
    case 1:
        if (GEX_AdvanceFrameTowardTarget(gob)) {
            if (gob->gob_work7 && !gLevelTransitionProxyCoordinates[6][0] && gShowMapTutorials &&
                gex_settings_hints_on_level_map()) {
                gLevelTransitionProxyCoordinates[6][0] = 1;
                HelpBoxNew(0xa00000, 0x6e0000, STRING_CHOOSEREMOTEANDPRESSJUMP, 2);
            }
            gob->gob_state = 2;
            return;
        }
        break;
    case 2:
        if (reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padJustOnButtons.buttonC ||
            gInputCharacterCode == 9 || gInputCharacterCode == 0x1b) {
            gob->gob_work3 = 0xffc00000;
            SND_PlaySoundNoPosition(0x48, 0xff);
            gob->gob_state = 3;
        } else if (reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padJustOnButtons.buttonLeft) {
            if (--gob->gob_work2 < 0)
                gob->gob_work2 = 0;
        } else if (reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padJustOnButtons.buttonRight) {
            if (++gob->gob_work2 > gob->gob_work7)
                gob->gob_work2 = gob->gob_work7;
        } else if ((reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padJustOnButtons.buttonB ||
                    gInputCharacterCode == 0xd) &&
                   !gob->gob_work2) {
            if (gex_settings_hints_on_level_map())
                HelpBoxNew(0xa00000, 0x6e0000, STRING_CHOOSEREMOTEANDPRESSJUMP, 2);
        }
        else if ((reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padJustOnButtons.buttonB ||
                  gInputCharacterCode == 0xd) &&
                 gob->gob_work7) {
            selectedLevel = map_advance_to_available_tv(0, gob->gob_work1 + gob->gob_work2);
            if (gCurrentLevelIndex == selectedLevel)
                return;
            if (reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonL &&
                reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonR)
                gLevelStartDoorFlags[selectedLevel] = 0;
            remote = RemoteFindWithLevel(selectedLevel);
            if (remote && selectedLevel >= 0x31 && selectedLevel <= 0x36 &&
                (gLevelRemoteCollectionFlags[selectedLevel] & 1))
                return;
            if (!remote) {
                if (gCurrentLevelIndex == 0x37 || selectedLevel < 0x31 || selectedLevel > 0x36) {
                    assert_fail(reinterpret_cast<const char *>(kStrLevelTvRemoteSelectionERRORRemoteIsNotForTvInT));
                    return;
                }
                remote = map_find_other_hub_tv();
                if (!remote) {
                    assert_fail(reinterpret_cast<const char *>(kStrLevelTvRemoteSelectionERRORRemoteIsNotForTvInT));
                    return;
                }
            }
            SND_PlaySoundNoPosition(99, 0xff);
            gob->gob_work4 = selectedLevel;
            gob->gob_work3 = 0xffc00000;
            gob->set_work_ptr_slot(5, remote);
            gob->gob_state = 4;
            SND_PlaySoundNoPosition(0x48, 0xff);
        }
        switch (gCurrentCheatCode) {
        case 0:
            gCurrentCheatCode = 0xb;
            while ((mapObject = GOB_FindFirstWithType(0xdc)) != 0) {
                if (mapObject->gob_work1 >= 0)
                    gLevelRemoteCollectionFlags[mapObject->gob_work1] |= 1;
                mapObject->gob_type = -1;
            }
            while ((mapObject = GOB_FindFirstWithType(-1)) != 0)
                mapObject->gob_type = 0xdc;
            gob->gob_work3 = 0xffc00000;
            gob->gob_state = 3;
            SND_PlaySoundNoPosition(0x48, 0xff);
            gTitleScreenCheatProcessed = 1;
            return;
        case 1:
            gLevelTransitionRequested = 1;
            gTitleScreenCheatProcessed = 1;
            gCurrentCheatCode = 0xb;
            gGameLevelFlowState = 0;
        }
        return;
    case 3:
        if (GEX_AdvanceFrameTowardTarget(gob)) {
            gob->gob_state = 0;
            gLevelMapRemoteSelectionBusy = 0;
            return;
        }
        break;
    case 4:
        if (GEX_AdvanceFrameTowardTarget(gob)) {
            SND_PlaySoundNoPosition(100, 0xff);
            gob->gob_work6 = 0x1e;
            gob->gob_state = 5;
            return;
        }
        break;
    case 5:
        if (!gob->gob_work6) {
            gLevelRemoteCollectionFlags[gob->gob_work4] |= 1;
            if (gob->gob_work4 >= 0x31 && gob->gob_work4 <= 0x36) {
                GXObject *remoteObj = gob->work_ptr_slot<GXObject>(5);
                mapObject = map_find_remote_by_id(remoteObj->gob_work1);
                remoteObj->gob_work1 = gob->gob_work4;
                mapObject->gob_work1 = gob->gob_work4 << 16 | (mapObject->gob_work1 & 0xffff);
                mapObject->gob_work6 = (gob->gob_work4 & 0xf) | (mapObject->gob_work6 & 0xffff0000);
                mapObject->gob_work2 = (gLevelRemoteSelectionDirectionOffsets[mapObject->gob_work6 & 0xf] +
                                        gLevelAnimationFrame[mapObject->gob_work6 & 0xf] -
                                        1) << 16 |
                                       (gLevelAnimationFrame[mapObject->gob_work6 & 0xf] & 0xffff);
                mapObject->gob_currentFrameIndex = gLevelAnimationFrame[mapObject->gob_work6 & 0xf];
                mapObject->gob_work3 = mapObject->gob_currentFrameIndex << 16;
                remoteObj->gob_work1 = gob->gob_work4;
            } else
                gLevelRemoteDiscoveryFlags[gob->gob_work4] = 0;
            gob->gob_work5 = 0;
            gob->gob_work7 = map_count_available_tvs();
            gob->gob_work2 = 0;
            gob->gob_state = 0;
            gLevelMapRemoteSelectionBusy = 0;
            return;
        }
        break;
    case 6:
        GEX_AdvanceFrameTowardTarget(gob);
        if (gob->gob_maxxVel) {
            if (gob->gob_maxxVel == 0x19)
                HelpBoxNew(gob->gob_xpos, gob->gob_ypos - 0x180000, STRING_PressAnyKeyToContinue, 0);
            if (--gob->gob_maxxVel <= 0x14) {
                gob->gob_xAccl += gob->gob_xVel;
                gob->gob_yAccl += gob->gob_yVel;
                gob->gob_maxyVel -= 0xb34;
                return;
            }
        } else
            gob->gob_state = 0;
        break;
    case 7:
        if (GEX_AdvanceFrameTowardTarget(gob)) {
            gob->gob_state = 8;
            SND_PlaySoundNoPosition(100, 0xff);
            return;
        }
        break;
    case 8:
        if (gob->gob_leftEdge) {
            gob->gob_leftEdge--;
            gob->gob_newState += gob->gob_extra100[2];
            gob->gob_oldContourDist += gob->gob_extra100[3];
            gob->gob_extra100[1] += 0x99a;
            return;
        }
        gob->gob_work3 = 0xffc00000;
        gob->gob_flashTime = -1;
        gob->gob_state = 0;
        break;
    }
}
}
