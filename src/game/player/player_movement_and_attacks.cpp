#include "gex/game/collision_api.h"
#include "gex/game/globals.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"
#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/game/player.h"
#include "gex/game/object.h"
#include "gex/game/collision.h"
#include "gex/engine/globals.h"

// --- player_start_tail_slash_impl ---
extern "C" {

extern "C" void PlayerTailSlash(GXObject *);

extern "C" void PlayerStartTailSlashImpl(GXObject *player) {
    int voicePlaybackStarted;

    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    if ((int)player->gob_currentFrameIndex > 10) {
        player->gob_currentFrameIndex = static_cast<int32_t>(0x9);
    }
    if ((int)player->gob_state == 0x16 || (int)player->gob_state == 0x18) {
        player->gob_work3 = static_cast<int32_t>(0x1);
    } else {
        player->gob_work3 = static_cast<int32_t>(0x0);
    }
    player->gob_work0 = static_cast<int32_t>(0x0);
    player->gob_xAccl = static_cast<int32_t>(0x0);
    player->gob_state = static_cast<int32_t>(0x1c);
    player->gob_currentFrameGroup = static_cast<int32_t>(0x2b);
    voicePlaybackStarted = player_play_voice_clip_if_enabled(0x47);
    if (voicePlaybackStarted == 0) {
        gPlayerVoicePlaybackDelay = 0x66;
    }
    PlayerTailSlash(player);
}
}

// --- player_start_walk_impl ---
extern "C" {

void PlayerStartWalkImpl(GXObject *gob) {
    GOB_ResetState(reinterpret_cast<GXObject *>(gob));
    gob->gob_state = 0x15;
    gob->gob_currentFrameIndex = 0;
    gob->gob_currentFrameGroup = 0x25;
    gob->gob_maxxVel = 0x60000;
    gob->gob_work0 = 2;
    gob->gob_work1 = 0;
    gob->gob_work2 = reinterpret_cast<unsigned char *>(&gInputControllers)[1];
    PlayerWalk(gob);
}
}

// --- player_stop_falling ---
extern "C" {

void PlayerStopFalling(GXObject *player) {
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x00] == 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x01] == 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] == 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] == 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] == 0) {
        int fallProgress = player->gob_work0 + 0x8000;
        player->gob_work0 = fallProgress;
        if (fallProgress >= 0x10000) {
            player->gob_work0 = fallProgress - 0x10000;
            if (player->gob_currentFrameIndex == 3) {
                InitPlayerStand(reinterpret_cast<GXObject *>(player));
                return;
            }
            ++player->gob_currentFrameIndex;
        }
        player_update_horizontal_motion(reinterpret_cast<GXObject *>(player));
        player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(player));
        draw_character(gBlockAnims, reinterpret_cast<GXObject *>(player));
        return;
    }
    InitPlayerWalk(player);
}
}

// --- player_stop_leftward_motion_on_tile_contact ---
typedef unsigned int uint;
extern "C" {

int player_stop_leftward_motion_on_tile_contact(GXObject *player, unsigned char *block) {
    (void)block;
    if (gPlayerWallBounceVelocity == 0 && player->gob_xVel < 0 && gPlayerTileCollisionContacted != 0) {
        gPlayerHorizontalVelocityBeforeWallStop = player->gob_xVel;
        player->gob_xVel = 0;
    }
    return 1;
}
}

// --- player_stop_rightward_motion_on_tile_contact ---
typedef unsigned int uint;
extern "C" {

int player_stop_rightward_motion_on_tile_contact(GXObject *player, unsigned char *block) {
    (void)block;
    if (gPlayerWallBounceVelocity == 0 && player->gob_xVel > 0 && gPlayerTileCollisionContacted != 0) {
        gPlayerHorizontalVelocityBeforeWallStop = player->gob_xVel;
        player->gob_xVel = 0;
    }
    return 1;
}
}

// --- player_tail_bounce ---
extern "C" {

extern void InitPlayerBounceRise(GXObject *);

void PlayerTailBounce(GXObject *player) {
    int angle;

    gPlayerPlayerSideCrawlAttacksStateFlag = 1;
    angle = player->gob_work0 + 0x8000;
    player->gob_work0 = angle;
    if (angle >= 0x10000) {
        player->gob_work0 = angle - 0x10000;
        player->gob_currentFrameIndex = player->gob_currentFrameIndex + 1;
        if (player->gob_currentFrameIndex == 9) {
            gPlayerTailWhipHitOccurred = 0;
            InitPlayerBounceRise(player);
            return;
        }
        GOB_KeepOutOfTiles(reinterpret_cast<GXObject *>(player));
        PlayerBreakSomething(player);
    }
    player_update_horizontal_motion(reinterpret_cast<GXObject *>(player));
    player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(player));
    if (gPlayerTailWhipHitOccurred == 0) {
        draw_character(gBlockAnims, reinterpret_cast<GXObject *>(player));
    }
}
}

// --- player_tongue_lash ---
extern "C" {

void player_clear_tongue_lash_flag(void);
void InitPlayerSwallow(GXObject *);
void player_state_tongue_lash(GXObject *);

void PlayerTongueLash(GXObject *player) {
    if ((reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] != 0 ||
         reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] == 0) {
        player_clear_tongue_lash_flag();
        if (current_rider_object != 0) {
            InitPlayerSwallow(player);
            return;
        }
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) {
            InitPlayerStandJumpStart(player);
            return;
        }
        InitPlayerTailSlash(player);
        return;
    }

    if (++player->gob_work0 >= 1) {
        player->gob_work0 = 0;
        if (++player->gob_currentFrameIndex > 14) {
            player_clear_tongue_lash_flag();
            if (current_rider_object != 0) {
                InitPlayerSwallow(player);
                return;
            }
            if (player->gob_work3 != 0) {
                InitPlayerRun(player);
                return;
            }
            InitPlayerStand(reinterpret_cast<GXObject *>(player));
            return;
        }
        player_state_tongue_lash(player);
    }

    player_update_horizontal_motion(reinterpret_cast<GXObject *>(player));
    player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(player));
    if (draw_character(gBlockAnims, reinterpret_cast<GXObject *>(player)) == 0) {
        if (current_rider_object != 0) {
            InitPlayerSwallow(player);
            player_position_caught_object_at_mouth(player);
            return;
        }
        InitPlayerFall(reinterpret_cast<GXObject *>(player));
    }
    player_position_caught_object_at_mouth(player);
}
}

// --- player_tongue_up ---
extern "C" {

void player_clear_tongue_lash_flag(void);
void InitPlayerSwallow(GXObject *);
int collision_point_intersects_solid_tile(unsigned int, unsigned int);
void player_state_tongue_lash(GXObject *);

void InitPlayerLookup(GXObject *);
void player_finish_tongue_up(GXObject *player) {
    player_clear_tongue_lash_flag();
    if (current_rider_object) {
        InitPlayerSwallow(player);
        return;
    }
    InitPlayerLookup(player);
}
}

extern "C" void PlayerTongueUp(GXObject *player) {
    AngleEdges angleEdges;

    if ((reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] ||
         reinterpret_cast<unsigned char *>(&gInputControllers)[0x15]) &&
        !reinterpret_cast<unsigned char *>(&gInputControllers)[0x13]) {
        player_clear_tongue_lash_flag();
        if (current_rider_object) {
            InitPlayerSwallow(player);
            return;
        }
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14]) {
            InitPlayerStandJumpStart(player);
            return;
        }
        InitPlayerTailSlash(player);
        return;
    }

    if (CLD_ComputeAngleEdges(player, &angleEdges)) {
        if (collision_point_intersects_solid_tile((unsigned int)player->gob_xpos - 0xc0000U, angleEdges.top) ||
            collision_point_intersects_solid_tile((unsigned int)player->gob_xpos + 0xc0000U, angleEdges.top)) {
            player_finish_tongue_up(player);
            return;
        }
    }

    if (++player->gob_work0 >= 1) {
        player->gob_work0 = 0;
        if (++player->gob_currentFrameIndex <= 10) {
            player_state_tongue_lash(player);
        } else {
            player_finish_tongue_up(player);
            return;
        }
    }

    player_update_horizontal_motion(reinterpret_cast<GXObject *>(player));
    player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(player));
    player_position_caught_object_at_mouth(player);
    if (!draw_character(gBlockAnims, reinterpret_cast<GXObject *>(player))) {
        player_clear_tongue_lash_flag();
        if (current_rider_object)
            InitPlayerSwallow(player);
        InitPlayerFall(reinterpret_cast<GXObject *>(player));
    }
    return;
}

// --- player_try_air_tail_whack ---
typedef unsigned int uint;
extern "C" {
extern void InitPlayerJumpTailWhack(GXObject *);
uint player_try_air_tail_whack(GXObject *object) {
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] == 0 ||
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] != 0)
        return 0;
    InitPlayerJumpTailWhack(object);
    return 1;
}
}

// --- player_try_air_to_face_crawl ---
extern "C" {

extern "C" void InitPlayerAirToFaceCrawl(GXObject *);

extern "C" int player_try_air_to_face_crawl(GXObject *playerObject) {
    playerObject->gob_extra180[1] = playerObject->gob_xpos;
    playerObject->gob_extra180[2] = playerObject->gob_ypos;
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x02] != 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x05] == 0) {
        int hasFaceCrawlSupport = player_check_face_crawl_support(reinterpret_cast<void **>(playerObject));
        if (hasFaceCrawlSupport != 0) {
            InitPlayerAirToFaceCrawl(playerObject);
            return 1;
        }
    }
    return 0;
}
}

// --- player_try_air_tongue_lash ---
extern "C" {

extern "C" int player_try_air_tongue_lash(GXObject *playerObject) {
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] != 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] == 0) {
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x02] != 0)
            InitPlayerJumpTongueLashUp(playerObject);
        else
            InitPlayerJumpTongueLash(playerObject);
        return 1;
    }
    return 0;
}
}

// --- player_try_attach_to_platform_contact ---
extern "C" {

void player_follow_moving_platform(GXObject *);
void InitPlayerPlatAirToSideCrawl(GXObject *);
void player_try_attach_to_platform_contact(GXObject *platform, CollisionEvent *event, int side) {
    int isRight;
    int over;
    int under;
    int x;
    if (!(kPlayerMotionStateFlags[gPlayerObject->gob_state] & 2) || gPlayerButtonUnk10)
        return;
    switch (platform->gob_state) {
    case 0x3d:
    case 0x44:
    case 0x45:
    case 0x50:
    case 0x51:
    case 0x52:
        return;
    }
    if (side == 2) {
        if (!reinterpret_cast<unsigned char *>(&gInputControllers)[0x02])
            return;
        platform_support_object = platform;
        player_follow_moving_platform(gPlayerObject);
        gPlayerObject->gob_angle = gPlayerObject->gob_flags & 0x80000000 ? 0xc00000 : 0x400000;
        gPlayerObject->gob_ypos = event->a.bottom;
        x = gPlayerObject->gob_xpos;
        over = event->a.left - x + 0x180000;
        under = x - event->a.right + 0x180000;
        if (over > 0 && under > 0) {
        } else if (over > 0)
            gPlayerObject->gob_xpos = over + x + 0x10000;
        else if (under > 0)
            gPlayerObject->gob_xpos = x - under - 0x10000;
        InitPlayerPlatAirToSideCrawl(gPlayerObject);
    } else {
        isRight = side == 1;
        if ((isRight && reinterpret_cast<unsigned char *>(&gInputControllers)[0x01]) ||
            (!isRight && reinterpret_cast<unsigned char *>(&gInputControllers)[0x00])) {
            platform_support_object = platform;
            player_follow_moving_platform(gPlayerObject);
            if (isRight) {
                gPlayerObject->gob_flags |= 0x80000000;
                gPlayerObject->gob_xpos = event->a.left;
            } else {
                gPlayerObject->gob_flags &= 0x7fffffff;
                gPlayerObject->gob_xpos = event->a.right;
            }
            InitPlayerPlatAirToSideCrawl(gPlayerObject);
        }
    }
}
}

// --- player_try_bounce_fall ---
extern "C" {

extern "C" int player_try_bounce_fall(GXObject *playerObject) {
    if (gPlayerBubbleDriftState != 0 && reinterpret_cast<unsigned char *>(&gInputControllers)[0x03] != 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] == 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] == 0) {
        InitPlayerBounceFall(playerObject);
        return 1;
    }
    return 0;
}
}

// --- player_try_ground_action ---
extern "C" {

extern "C" int player_try_ground_action(GXObject *player) {
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] != 0) {
        InitPlayerTailSlash(player);
        return 1;
    }
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) {
        InitPlayerStandJumpStart(player);
        return 1;
    }
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] == 0) {
        return 0;
    }
    InitPlayerTongueLash(player);
    return 1;
}
}
