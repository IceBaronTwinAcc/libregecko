#include "gex/engine/level_api.h"
#include "gex/game/collision_api.h"
#include "gex/engine/audio_api.h"
#include "gex/game/globals.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"
#include "gex/game/globals.h"
#include "gex/game/player.h"
#include "gex/game/object.h"

#include <cstring>

// --- player_plat_side_outside90_trans_backward ---
extern "C" {
extern "C" void PlayerPlatSideOutside90TransBackward() {}
}

// --- player_platform_collision_noop_hook ---
extern "C" {
extern "C" void player_platform_collision_noop_hook() {}
}

// --- player_play_voice_clip_if_enabled ---
extern "C" {

extern "C" int player_play_voice_clip_if_enabled(int voice) {
    if (gAudioVoiceEffectsPlaybackEnabled)
        return 0;
    return 0;
}
}

// --- player_position_caught_object_at_mouth ---
extern "C" {

extern "C" void player_position_caught_object_at_mouth(GXObject *playerObject) {
    if (current_rider_object == 0)
        return;
    GXObject *caughtObject = static_cast<GXObject *>(current_rider_object);
    int mouthXOffset, mouthYOffset;
    int hasHotspot = GOB_GetHotSpot(playerObject, 1, 0, &mouthXOffset, &mouthYOffset);
    if (hasHotspot != 0) {
        caughtObject->gob_xpos = playerObject->gob_xpos + mouthXOffset;
        caughtObject->gob_ypos = playerObject->gob_ypos + mouthYOffset;
    }
}
}

// --- player_probe_face_crawl_support ---
extern "C" {
extern "C" void player_probe_face_crawl_support(void *player) {
    player_check_face_crawl_support(reinterpret_cast<void **>(player));
}
}

// --- player_probe_facing_tile_attribute_57 ---
typedef struct WallProbe {
    int dx;
    int dy;
} WallProbe;
extern "C" {
extern WallProbe gPlayerPlatformLandingProbeOffsets[];
int player_probe_facing_tile_attribute_57(GXObject *player) {
    int probeIndex;
    probeIndex = (player->gob_flags & 0x80000000 ? 8 : 0) | player->gob_angle >> 21;
    return M1_GetBlockAttributeIDAtPos(gBlockAnims,
                                       gPlayerPlatformLandingProbeOffsets[probeIndex].dx + player->gob_xpos,
                                       gPlayerPlatformLandingProbeOffsets[probeIndex].dy + player->gob_ypos) == 0x57;
}
}

// --- player_process_caught_object ---
extern "C" {

void player_process_caught_object(void) {
    if (current_rider_object) {
        GXObject *caughtObject = static_cast<GXObject *>(current_rider_object);
        gPlayerVoicePlaybackDelay = 0x6d;
        int objectType = caughtObject->gob_type;
        if ((objectType < 0x39 || objectType > 0x42) && objectType != 0x130 && objectType != 0xea) {
            gPlayerGroundContactState = 1;
            return;
        }
        gPlayerSwallowedObjectPending = 1;
        gPlayerPickupSelector = caughtObject->gob_type - 0x39;
        GOB_Remove(caughtObject);
    }
}
}

// --- player_push ---
extern "C" {

unsigned int player_set_stop_flag(void);
int player_set_stop_flag_tile_callback(GXObject *, unsigned char *);
int TILES_CheckOneXPoint(void *, GXObject *, int (*)(GXObject *, unsigned char *), int);
}

extern "C" void PlayerPush(GXObject *player) {
    if (gPlayerDamageState == 0) {
        ++gPlayerDamageState;
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x15]) {
            InitPlayerTailSlash(player);
            return;
        }
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14]) {
            InitPlayerStandJumpStart(player);
            return;
        }
        if (!reinterpret_cast<unsigned char *>(&gInputControllers)[0x13]) {
            int released;
            if (player->gob_flags & 0x80000000u)
                released = reinterpret_cast<unsigned char *>(&gInputControllers)[0x01] == 0;
            else
                released = reinterpret_cast<unsigned char *>(&gInputControllers)[0x00] == 0;
            if (released) {
                InitPlayerStand(reinterpret_cast<GXObject *>(player));
                return;
            }
            player->gob_xpos += reinterpret_cast<unsigned char *>(&gInputControllers)[0x01] ? 0x20000 : -0x20000;
            gPlayerHorizontalStopDetected = 0;
            TILES_CheckOneXPoint(gBlockAnims, player, player_set_stop_flag_tile_callback, -0x180000);
            if (gPlayerHorizontalStopDetected == 0) {
                InitPlayerWalk(player);
                return;
            }
        } else {
            InitPlayerTongueLash(player);
            return;
        }
    }
    ++player->gob_work0;
    if (player->gob_work0 >= 4) {
        player->gob_work0 = 0;
        ++player->gob_currentFrameIndex;
    }
    player_update_horizontal_motion(reinterpret_cast<GXObject *>(player));
    player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(player));
    if (gPlayerDamageState < 2 && draw_character(gBlockAnims, reinterpret_cast<GXObject *>(player)) == 0) {
        InitPlayerFall(reinterpret_cast<GXObject *>(player));
    }
}

// --- player_push_pending_contact_to_history ---
extern "C" {

extern "C" void player_push_pending_contact_to_history() {
    int pendingContact = gPlayerPendingContactHudIcon;
    if (pendingContact >= 0) {
        gEatenObjectQueue[2] = gEatenObjectQueue[1];
        gEatenObjectQueue[1] = gEatenObjectQueue[0];
        gPlayerPendingContactHudIcon = -1;
        gEatenObjectQueue[0] = pendingContact;
    }
}
}

// --- player_record_airborne_motion_and_clear_speed ---
extern "C" {

extern "C" int player_record_airborne_motion_and_clear_speed(GXObject *player, unsigned char *unused) {
    (void)unused;
    if (player->gob_yVel > 0)
        gPlayerAirVelocity = 1;
    if (!gPlayerWallBounceVelocity)
        player->gob_yVel = 0;
    return 1;
}
}

// --- player_recover_airborne_rotation_and_scale ---
extern "C" {
void player_state_unknown(GXObject *playerState) {
    if (playerState->gob_angle != 0) {
        int v = playerState->gob_angle;
        int d = v < 0 ? -v : v;
        int dir = -v;
        if (d > 0x800000)
            dir = -dir;
        if (d >= 0x200000)
            d = 0x200000;
        if (dir > 0)
            playerState->gob_angle = v + d;
        else
            playerState->gob_angle = v - d;
        playerState->gob_angle &= 0xff0000;
        GOB_KeepOutOfTiles(reinterpret_cast<GXObject *>(playerState));
    }
    if (gPlayerScaleResetEnabled == 0)
        return;
    int value = playerState->gob_xScale;
    if (value < 0x10000) {
        value += 0x2000;
        playerState->gob_xScale = value;
        if (value >= 0x10000)
            value = 0x10000;
    } else {
        if (value > 0x10000) {
            value -= 0x2000;
            playerState->gob_xScale = value;
            if (value <= 0x10000)
                value = 0x10000;
        }
    }
    playerState->gob_xScale = value;
    value = playerState->gob_yScale;
    if (value < 0x10000) {
        value += 0x2000;
        playerState->gob_yScale = value;
        if (value <= 0x10000)
            value = 0x10000;
        playerState->gob_yScale = value;
        return;
    }
    if (value <= 0x10000)
        return;
    value -= 0x2000;
    playerState->gob_yScale = value;
    if (value <= 0x10000)
        value = 0x10000;
    playerState->gob_yScale = value;
}
}

// --- player_reset_powerups ---
extern "C" {

extern "C" void player_reset_powerups(GXObject *player) {
    gPlayerCollisionTileResolutionLethalContactsState = 0;
    gPlayerTileCollisionPending = 0;
    gPlayerPlatformContactPending = 0;
    gPlayerPlayerStartStandingJumpState = 0;
    gPlayerCollisionResponsePending = 0;
    if (player != 0 && gPlayerScaleResetEnabled != 0) {
        const int scale[] = {0x10000, 0x10000};
        std::memcpy(&player->gob_xScale, scale, sizeof(scale));
    }
}
}

// --- player_run_skidding ---
extern "C" {
int abs(int);
void InitPlayerRunSkidStop(GXObject *);

unsigned int player_set_stop_flag(void);
int player_set_stop_flag_tile_callback(GXObject *, unsigned char *);
int TILES_CheckOneXPoint(void *, GXObject *, int (*)(GXObject *, unsigned char *), int);
void InitPlayerRunTurn(GXObject *);

void PlayerRunSkidding(GXObject *player) {
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x00] == 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x01] == 0) {
        if (((player->gob_flags & 0x80000000u) != 0 && player->gob_xVel < 0) ||
            ((player->gob_flags & (unsigned)0x80000000u) == 0 && player->gob_xVel > 0)) {
            InitPlayerRunSkidStop(player);
            return;
        }
        if (player_try_ground_action(reinterpret_cast<GXObject *>(player)) == 0) {
            player_update_horizontal_motion(reinterpret_cast<GXObject *>(player));
            player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(player));
            if (draw_character(gBlockAnims, reinterpret_cast<GXObject *>(player)) == 0) {
                InitPlayerFalling(reinterpret_cast<void **>(player));
                return;
            }
            gPlayerHorizontalStopDetected = 0;
            TILES_CheckOneXPoint(gBlockAnims, player, player_set_stop_flag_tile_callback, -0x180000);
            if (gPlayerHorizontalStopDetected != 0) {
                InitPlayerStand(reinterpret_cast<GXObject *>(player));
                return;
            }
            EFECT_AddPuff(player->gob_xpos, player->gob_ypos, player->gob_flags & 0x80000000u, player->gob_angle,
                          player->gob_flags & 0x0fu);
            int velocity = player->gob_xVel;
            if (abs(velocity) < 0x10000 || ((velocity > 0) - (velocity < 0)) != player->gob_work1) {
                InitPlayerRunSkidStop(player);
                return;
            }
        }
    } else {
        if (((player->gob_flags & 0x80000000u) != 0 &&
             reinterpret_cast<unsigned char *>(&gInputControllers)[0x01] != 0) ||
            ((player->gob_flags & 0x80000000u) == 0 &&
             reinterpret_cast<unsigned char *>(&gInputControllers)[0x00] != 0)) {
            InitPlayerRun(player);
            return;
        }
        InitPlayerRunTurn(player);
    }
}
}
