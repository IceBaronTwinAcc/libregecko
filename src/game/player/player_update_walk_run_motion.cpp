#include "gex/game/collision_api.h"
#include "gex/game/player.h"
#include "gex/game/player_api.h"
#include "gex/game/globals.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object.h"

extern "C" {
void InitPlayerRunSkid(GXObject *);
void InitPlayerSkid(GXObject *);
void InitPlayerTurn(GXObject *);
unsigned int player_set_stop_flag(void);
int player_set_stop_flag_tile_callback(GXObject *, unsigned char *);
int TILES_CheckOneXPoint(void *, GXObject *, int (*)(GXObject *, unsigned char *), int);
void InitPlayerPush(GXObject *);
}
extern "C" int player_update_walk_run_motion(GXObject *player, int velocity) {
    int hasLandingSupport, animationType;
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x01] == 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x00] == 0 && gGameInitializationState == 0) {
        if (player->gob_state == 22) {
            InitPlayerRunSkid(player);
            return 0;
        }
        InitPlayerSkid(player);
        return 0;
    }
    animationType = player->gob_state;
    if (animationType == 22 && reinterpret_cast<unsigned char *>(&gInputControllers)[0x08] == 0 &&
        gGameInitializationState == 0) {
        InitPlayerWalk(player);
        return 0;
    }
    if (animationType == 21 && reinterpret_cast<unsigned char *>(&gInputControllers)[0x08] != 0) {
        InitPlayerRun(player);
        return 0;
    }
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x01] == 0 && gGameInitializationState == 0) {
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x00] != 0) {
            if (player->gob_xAccl > 0) {
                if (animationType == 22) {
                    InitPlayerRunSkid(player);
                    return 0;
                }
                InitPlayerTurn(player);
                return 0;
            }
            player->gob_flags &= 0x7fffffffU;
            player->gob_xAccl = -velocity;
        } else {
            --player->gob_work0;
            animationType = player->gob_flags;
            if (player->gob_work2 == 0) {
                player->gob_flags = (uint32_t)animationType & 0x7fffffffU;
                player->gob_xAccl = -velocity;
            } else {
                player->gob_flags = (uint32_t)animationType | 0x80000000U;
                player->gob_xAccl = velocity;
            }
        }
    } else {
        if (player->gob_xAccl < 0) {
            if (animationType == 22) {
                InitPlayerRunSkid(player);
                return 0;
            }
            InitPlayerTurn(player);
            return 0;
        }
        animationType = player->gob_flags;
        player->gob_flags = (uint32_t)animationType | 0x80000000U;
        player->gob_xAccl = velocity;
    }
    player_update_horizontal_motion(reinterpret_cast<GXObject *>(player));
    if (gGameInitializationState != 0)
        return 1;
    player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(player));
    if (gPlayerDamageRecoveryState == 0) {
        hasLandingSupport = draw_character(gBlockAnims, reinterpret_cast<GXObject *>(player));
        if (hasLandingSupport == 0) {
            gPlayerDamageRecoveryState = 1;
            InitPlayerFall(reinterpret_cast<GXObject *>(player));
            return 0;
        }
    }
    gPlayerDamageRecoveryState = 1;
    gPlayerHorizontalStopDetected = 0;
    TILES_CheckOneXPoint(gBlockAnims, player, player_set_stop_flag_tile_callback, -0x180000);
    if (gPlayerHorizontalStopDetected != 0) {
        InitPlayerPush(player);
        return 0;
    }
    return 1;
}