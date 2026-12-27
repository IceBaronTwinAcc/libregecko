#include "gex/engine/level_api.h"
#include "gex/game/globals.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
#include "gex/game/player.h"
#include "gex/game/player_api.h"
#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/engine/audio_api.h"
#include "gex/game/object.h"
#include "gex/game/collision.h"

#include <cstring>

// --- player_air_to_face_crawl ---
extern "C" {
void PlayerAirToFaceCrawl(GXObject *player) {
    player->gob_work0 += 1;
    if (player->gob_work0 >= 1) {
        if (player->gob_currentFrameIndex == 3) {
            InitPlayerFaceStick(player);
            return;
        }
        player->gob_work0 = 0;
        player->gob_currentFrameIndex += 1;
    }
}
}

// --- player_air_to_side_crawl ---
extern "C" {
extern void InitPlayerSideCrawl(GXObject *);
void PlayerAirToSideCrawl(GXObject *player) {
    player->gob_work0 += 1;
    if (player->gob_work0 >= 1) {
        if (player->gob_currentFrameIndex == 4) {
            InitPlayerSideCrawl(player);
            return;
        }
        player->gob_work0 = 0;
        player->gob_currentFrameIndex += 1;
    }
}
}

// --- player_apply_horizontal_input_in_air ---

extern "C" void player_apply_horizontal_input_in_air(GXObject *player, int accelerationAmount) {
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x00] != 0) {
        if (player->gob_xVel > 0 && gPlayerBounceVelocityIndex == 0) {
            player->gob_xVel = 0;
            player->gob_xAccl = 0;
            return;
        }
        player->gob_xAccl = -accelerationAmount;
        player->gob_flags &= 0x7fffffff;
        return;
    }
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x01] != 0) {
        if (player->gob_xVel < 0 && gPlayerBounceVelocityIndex == 0) {
            player->gob_xVel = 0;
            player->gob_xAccl = 0;
            return;
        }
        player->gob_xAccl = accelerationAmount;
        player->gob_flags |= 0x80000000;
        return;
    }
    if (player->gob_xVel > 0x10000) {
        player->gob_xAccl = -0x4000;
        return;
    }
    if (player->gob_xVel < -0x10000) {
        player->gob_xAccl = 0x4000;
        return;
    }
    player->gob_xAccl = 0;
}

// --- player_apply_horizontal_target_correction ---

extern "C" void player_apply_horizontal_target_correction(GXObject *playerObject) {
    if (gPlayerOb271StateFlag == 0)
        return;
    int playerX = playerObject->gob_xpos;
    int correctionDivisor = gObject271ContactXPosition - playerX;
    if (correctionDivisor >= 0x300000)
        correctionDivisor = 0x300000;
    if (correctionDivisor <= -0x300000)
        correctionDivisor = -0x300000;
    correctionDivisor >>= 16;
    if (correctionDivisor == 0)
        return;
    if (gPlayerOb271StateFlagSlot3 != 0) {
        if (kPlayerMotionStateFlags[playerObject->gob_state] & 0x20) {
            playerObject->gob_xVel += 0x50000 / correctionDivisor;
        } else {
            playerObject->gob_xpos = playerX + 0x50000 / correctionDivisor;
        }
    } else {
        if (kPlayerMotionStateFlags[playerObject->gob_state] & 0x20) {
            playerObject->gob_xVel += -0x20000 / correctionDivisor;
        } else {
            playerObject->gob_xpos = playerX + -0x50000 / correctionDivisor;
        }
    }
}

// --- player_apply_pending_vertical_impulse ---
extern "C" {

int player_apply_pending_vertical_impulse(GXObject *playerObject) {
    if (gPlayerWallBounceVelocity < 0) {
        gPlayerWallBounceVelocity = 0;
        player_init_falling_motion(reinterpret_cast<GXObject *>(playerObject));
        return 1;
    }
    if (gPlayerWallBounceVelocity > 0) {
        int savedAcceleration;
        int pendingVelocity;
        pendingVelocity = gPlayerWallBounceVelocity;
        savedAcceleration = playerObject->gob_yVel;
        gPlayerWallBounceVelocity = 0;
        player_start_standing_jump(reinterpret_cast<GXObject *>(playerObject));
        playerObject->gob_yVel = savedAcceleration;
        playerObject->gob_work2 = pendingVelocity;
        return 1;
    }
    return 0;
}
}

// --- player_apply_tile_motion_effects_once_per_frame ---
extern "C" {
extern unsigned int gPlayerFaceCrawlSupportLastUpdateFrame;
extern GXObject *gPlayerFaceCrawlSupportLastPlayerObject;
extern int gPlayerFaceCrawlSupportFound;
struct Level;

void player_try_spawn_bubble(GXObject *);

int32_t player_apply_tile_motion_effects_once_per_frame(GXObject *playerObject) {
    unsigned int attribute;

    if ((static_cast<unsigned int>(gGameFrameCounter) != gPlayerFaceCrawlSupportLastUpdateFrame) ||
        (gPlayerFaceCrawlSupportLastPlayerObject != playerObject)) {
        gPlayerFaceCrawlSupportLastPlayerObject = playerObject;
        gPlayerFaceCrawlSupportLastUpdateFrame = gGameFrameCounter;

        attribute = M1_GetBlockAttributeIDAtPos(gBlockAnims, playerObject->gob_xpos, playerObject->gob_ypos);

        switch (attribute) {
        case 0x2d:
            if ((gGameFrameCounter & 0x3f) == 0)
                VSIT_PlayVoiceSituation(0x3d);
            VFX_Play(0x3d);
            playerObject->gob_xpos -= 0x30000;
            gPlayerFaceCrawlSupportFound = 1;
            break;

        case 0x2e:
            if ((gGameFrameCounter & 0x3f) == 0)
                VSIT_PlayVoiceSituation(0x3d);
            VFX_Play(0x3d);
            playerObject->gob_xpos += 0x30000;
            gPlayerFaceCrawlSupportFound = 1;
            break;

        case 0x54:
            VFX_Play(0x19);
            playerObject->gob_xpos -= 0x10000;
            player_try_spawn_bubble(playerObject);
            gPlayerFaceCrawlSupportFound = 1;
            break;

        case 0x55:
            VFX_Play(0x19);
            player_try_spawn_bubble(playerObject);
            playerObject->gob_xpos += 0x10000;
            gPlayerFaceCrawlSupportFound = 1;
            break;

        default:
            gPlayerFaceCrawlSupportFound = 0;
            break;
        }
    }

    return gPlayerFaceCrawlSupportFound;
}
}

// --- player_bounce_un_fall ---
extern "C" {
extern "C" void PlayerBounceUnFall(void *player) {
    InitPlayerFall(reinterpret_cast<GXObject *>(player));
}
}

// --- player_break_something ---
extern "C" {
extern "C" unsigned int PlayerTryBreakStuff(int, int);

extern "C" unsigned int PlayerBreakSomething(GXObject *playerObject) {
    unsigned int result = 0;
    int hotSpotXOffset, hotSpotYOffset;
    if (GOB_GetHotSpot(playerObject, 0, 0, &hotSpotXOffset, &hotSpotYOffset) != 0) {
        result = PlayerTryBreakStuff(playerObject->gob_xpos + hotSpotXOffset, playerObject->gob_ypos + hotSpotYOffset);
    }
    if (GOB_GetHotSpot(playerObject, 3, 0, &hotSpotXOffset, &hotSpotYOffset) != 0) {
        result |= PlayerTryBreakStuff(playerObject->gob_xpos + hotSpotXOffset, playerObject->gob_ypos + hotSpotYOffset);
    }
    if (GOB_GetHotSpot(playerObject, 3, 1, &hotSpotXOffset, &hotSpotYOffset) != 0) {
        result |= PlayerTryBreakStuff(playerObject->gob_xpos + hotSpotXOffset, playerObject->gob_ypos + hotSpotYOffset);
    }
    return result;
}
}

// --- player_check_face_crawl_support ---
extern "C" {
extern "C" int player_has_full_face_crawl_support_bottom(void **);

int player_check_face_crawl_support(void **playerObject) {
    if (player_has_full_face_crawl_support_left(reinterpret_cast<GXObject *>(playerObject)) &&
        player_has_full_face_crawl_support_right(reinterpret_cast<GXObject *>(playerObject)) &&
        player_has_full_face_crawl_support_top(reinterpret_cast<GXObject *>(playerObject)) &&
        player_has_full_face_crawl_support_bottom(playerObject))
        return 1;
    return 0;
}
}

// --- player_check_horizontal_tile_collision ---
extern "C" {

extern "C" int TILES_CheckXTileClid(void *, GXObject *, int (*)(GXObject *, unsigned char *));
extern "C" int player_stop_leftward_motion_on_tile_contact(GXObject *, unsigned char *);
extern "C" int player_stop_rightward_motion_on_tile_contact(GXObject *, unsigned char *);
extern "C" void player_check_horizontal_tile_collision(void *p1, GXObject *object) {
    TILES_CheckXTileClid(p1, object,
                         object->gob_xVel < 0 ? player_stop_leftward_motion_on_tile_contact
                                              : player_stop_rightward_motion_on_tile_contact);
}
}

// --- player_clear_face_crawl_support_samples ---
extern "C" {

void player_clear_face_crawl_support_samples(void) {
    std::memset(gPlayerPlayerAirborneFaceCrawlTableSlot3, 0, sizeof(gPlayerPlayerAirborneFaceCrawlTableSlot3));
    std::memset(gPlayerPlayerAirborneFaceCrawlTableSlot2, 0, sizeof(gPlayerPlayerAirborneFaceCrawlTableSlot2));
    std::memset(gPlayerPlayerAirborneFaceCrawlTable, 0, sizeof(gPlayerPlayerAirborneFaceCrawlTable));
    std::memset(gPlayerPlayerAirborneFaceCrawlTableSlot4, 0, sizeof(gPlayerPlayerAirborneFaceCrawlTableSlot4));
}
}

// --- player_clear_tongue_lash_flag ---
extern "C" {

extern "C" void player_clear_tongue_lash_flag(void) {
    gPlayerPlayerStateFlag = 0;
}
}

// --- player_clid ---
extern "C" {

void effect_spawn_tail_whack_impact_at_contact(void *, void *);
void PlayerClid(GXObject *player, CollisionEvent *collision) {
    GXObject *object;
    int state;
    int *frame;
    int *oldFrame;
    int direction;
    int edge;
    int scale;
    int x;

    if (collision->code == 0)
        return;
    state = (*player->hit_box()) & 0xffff;
    object = player->hit_object();
    if (state == 3) {
        if (current_rider_object == nullptr && (static_cast<int32_t>(object->gob_flags) & 0x200000) != 0) {
            current_rider_object = object;
            GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(object), reinterpret_cast<GXObject *>(player));
            player_position_caught_object_at_mouth(player);
        }
        return;
    }
    if (state != 1)
        return;
    state = (*object->hit_box()) & 0xffff;
    if (state == 6 || state == 7 || state == 8 || player->gob_state != 4)
        return;
    direction = (static_cast<int32_t>(object->gob_flags) & 0xf00) >> 8;
    frame = reinterpret_cast<int *>(GOB_GetCurrentFrameWithDefault(object));
    oldFrame = (int *)GOB_GetOldFrame(object);
    if (oldFrame == 0 || frame == 0)
        return;
    if (direction == 3 || direction == 0xb || direction == 10) {
        if ((*frame & 2) != 0)
            return;
        if (direction == 3) {
            x = collision->a.top;
            if (oldFrame == 0)
                edge = x - 0x100000;
            else {
                edge = x;
                if ((*oldFrame & 2) != 0)
                    return;
            }
            if (object->gob_ypos < x || object->gob_yold >= edge)
                return;
            gPlayerTailWhipHitOccurred = 1;
            player->gob_newState = 3;
            effect_spawn_tail_whack_impact_at_contact(player, collision);
            object->gob_f114 = 0;
            object->gob_topEdge = x;
            object->gob_ypos = x;
            return;
        }
        effect_spawn_tail_whack_impact_at_contact(player, collision);
        gPlayerTailWhipHitOccurred = 1;
        player->gob_newState = 3;
        return;
    }
    if ((static_cast<int32_t>(object->gob_flags) & 0x40000000))
        edge = -frame[3];
    else
        edge = frame[1];
    edge >>= 16;
    scale = object->gob_yScale;
    if (player->gob_ypos < object->gob_ypos + edge * scale)
        return;
    if ((static_cast<int32_t>(object->gob_flags) & 0x40000000))
        edge = -oldFrame[3];
    else
        edge = oldFrame[1];
    edge >>= 16;
    if (player->gob_yold >= object->gob_yold + edge * scale)
        return;
    gPlayerTailWhipHitOccurred = 1;
    player->gob_newState = 3;
    effect_spawn_tail_whack_impact_at_contact(player, collision);
}
}

// --- player_collect_face_crawl_support_samples ---
extern "C" void player_clear_face_crawl_support_samples(void);
extern "C" void player_sample_tile_face_crawl_support(void *player);
extern "C" void player_sample_object_face_crawl_support(void *player, void *q);

extern "C" void player_collect_face_crawl_support_samples(void *player) {
    player_clear_face_crawl_support_samples();
    player_sample_tile_face_crawl_support(player);
    void *other = gPlayerPlayerFaceSupportTransitionsPointerSlot2;
    if (other) {
        player_sample_object_face_crawl_support(player, other);
    }
    other = gPlayerPlayerFaceSupportTransitionsPointer;
    if (other) {
        player_sample_object_face_crawl_support(player, other);
    }
}

// --- player_come_out_tube ---
extern "C" {
extern "C" void PlayerComeOutTube() {}
}

// --- player_commit_pending_swallow ---
extern "C" {

extern "C" void player_commit_pending_swallow(void) {
    if (gPlayerSwallowedObjectPending) {
        gGameWorldFreezeCount++;
        gCollisionCollisionTileResolutionLethalContactsCounter++;
        gPlayerPickupContactPending = 0;
        gPlayerSwallowedObjectPending = 0;
        gPlayerLethalContactPending = 1;
    }
}
}
