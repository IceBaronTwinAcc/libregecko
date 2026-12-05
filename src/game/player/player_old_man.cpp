#include "gex/engine/audio_api.h"
#include "gex/game/collision_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
#include "gex/game/player.h"
#include "gex/game/player_api.h"
#include "gex/game/globals.h"
#include "gex/engine/script_api.h"
extern "C" {

extern "C" void PlayerOldMan(void **playerState) {
    int drawSucceeded;

    if (gCurrentLevelIndex != 0x44) {
        drawSucceeded = draw_character(gBlockAnims, reinterpret_cast<GXObject *>(playerState));
        if (drawSucceeded == 0) {
            VSIT_UnforceVoiceSituation();
            InitPlayerFall(reinterpret_cast<GXObject *>(playerState));
            return;
        }
    }
    GOB_ProcessEvents(reinterpret_cast<GXObject *>(playerState));
    if (playerState[4] == (void *)0) {
        playerState[3] = gScriptCurrentGlob;
        if (gPlayerInitializationComplete != 0) {
            gPlayerInitializationComplete = 0;
            VSIT_UnforceVoiceSituation();
        }
        InitPlayerStand(reinterpret_cast<GXObject *>(playerState));
    }
}
}
