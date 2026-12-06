#include "gex/game/globals.h"
#include "gex/engine/audio_api.h"
#include "gex/game/object.h"
#include "gex/engine/globals.h"
#include "gex/engine/debug.h"
#include "gex/game/gob.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"
#include "gex/game/settings.h"

extern "C" {

extern int gLevelMapPlayerInitialized;

extern char kStrLevelMapCouldnTCreateBarObject[];

void map_update_tv_and_remote_selection(GXObject *);
void map_draw_remote_selection(GXObject *);
unsigned int map_count_available_tvs(void);

void HelpBoxNew(int, int, char *, int);
void input_save_bindings_and_set_defaults(void);
}

extern "C" void MapPlayerInit(GXObject *player) {
    GXObject *bar;
    int i;
    gLevelMapPlayerPathSpeed = 4;
    gLevelTransitionProxyCoordinates[4][0] = 0;
    gLevelMapPlayerInitializationDone = 0;
    player->gob_work0 = 0;
    player->gob_work5 = 4;
    player->gob_currentFrameGroup = 0x19;
    player->gob_work2 = 8;
    player->gob_work6 = 4;
    player->gob_work7 &= 0xffffff;
    GOB_SetObjectDisplayPriority(reinterpret_cast<GXObject *>(player), 4);
    gPlayerObject = player;
    gLevelM1EnterLevelStateFlag = 1;
    gCameraLevelIntroEnabled = 0;
    bar = GOB_AddObject(0, 0, 0, player->load_data());
    if (!bar)
        assert_fail(reinterpret_cast<const char *>(kStrLevelMapCouldnTCreateBarObject));
    bar->set_init_fn(GXInitCallback(nullptr));
    bar->set_doit_fn(&map_update_tv_and_remote_selection);
    bar->set_draw_fn(&map_draw_remote_selection);
    GOB_SetObjectDisplayPriority(reinterpret_cast<GXObject *>(bar), 9);
    bar->gob_work0 = static_cast<int32_t>(0xffc00000);
    bar->gob_work3 = static_cast<int32_t>(0xffc00000);
    bar->gob_work7 = static_cast<int32_t>(map_count_available_tvs());
    bar->gob_flashTime = -1;
    for (i = 0; i < 0x90; i++)
        gLevelMapDrawRemoteSelectionTable[i] = UTL_ReallyRandom32() & 0x1f;
    if (gPlayerBonusRemoteCollectionMask == 0x1f && !GetRemoteStatus(0x35))
        CollectAnItem(0x1003500);
    if (GetRemoteStatus(0x32) && !GetRemoteStatus(0x31))
        CollectAnItem(0x1003100);
    gLevelTransitionProxyCoordinates[7][0] = 0;
    player->gob_work7 &= 0xffff000f;
    VSIT_PlayVoiceSituation(7);
    switch (player->gob_work7 & 0xf) {
    case 1:
        VSIT_PlayVoiceSituation(8);
        VFX_Play(8);
        break;
    case 2:
        VSIT_PlayVoiceSituation(0x2e);
        VFX_Play(0x2e);
        break;
    case 3:
        VSIT_PlayVoiceSituation(0x1e);
        VFX_Play(0x1e);
        break;
    case 4:
        VSIT_PlayVoiceSituation(0x39);
        VFX_Play(0x39);
        break;
    case 6:
        VSIT_PlayVoiceSituation(0x27);
        VFX_Play(0x27);
        break;
    case 7:
        VSIT_PlayVoiceSituation(0x39);
        VFX_Play(0x39);
        break;
    }
    if (gCurrentLevelIndex == 0x37 && !gLevelMapPlayerInitialized && gShowMapTutorials &&
        gex_settings_hints_on_level_map()) {
        gLevelMapPlayerInitialized = 1;
        HelpBoxNew(0xa00000, 0x640000, STRING_TOENTERALEVEL, 3);
    }
    input_save_bindings_and_set_defaults();
}
