#include "gex/game/collision_api.h"
#include "gex/game/object_api.h"
#include "gex/game/globals.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/level_blocks.h"
#include "gex/game/player_api.h"
#include "gex/game/globals.h"
#include "gex/engine/audio_api.h"
#include "gex/engine/debug.h"
#include "gex/game/level_entry.h"
#include "gex/game/object.h"

#include "gex/engine/globals.h"
#include "gex/engine/script_api.h"

// --- player_count_face_crawl_support_samples ---
extern "C" {

extern "C" int player_count_face_crawl_support_samples() {
    int sampleCount = 0;
    for (int i = 0; i < 4; i++)
        sampleCount += gPlayerPlayerAirborneFaceCrawlTableSlot3[i] + gPlayerPlayerAirborneFaceCrawlTable[i] +
                       gPlayerPlayerAirborneFaceCrawlTableSlot2[i] + gPlayerPlayerAirborneFaceCrawlTableSlot4[i];
    return sampleCount;
}
}

// --- player_damage ---
extern "C" {

extern int gPlayerPlayerFaceActionsDamageStateFlagSlot5;

void PlayerDamage(void) {
    int state;
    int32_t *damageTimer;
    if (gCurrentLevelIsBonus != 0) {
        gPlayerBonusLevelDamageOccurred = 1;
        return;
    }
    if (gPlayerObject != 0 && gPlayerHitPointCount != 0 && gPlayerPlayerFaceActionsDamageStateFlagSlot5 == 0 &&
        gPlayerInvincibilityCheatEnabled == 0 &&
        (kPlayerMotionStateFlags[state = gPlayerObject->gob_state] & 0xf0000000U) != 0x50000000U &&
        gPlayerCollisionResponsePending == 0 && (damageTimer = &gPlayerObject->gob_flashTime, *damageTimer == 0) &&
        state != 2 && state != 1) {
        if (gPlayerPendingContactHudIcon >= 0) {
            gPlayerPendingContactHudIcon = -1;
        } else {
            if (gPlayerHitPointCount == 1) {
                PlayerKill();
                return;
            }
            --gPlayerHitPointCount;
        }
        ++gCameraHorizontalScrollOffset;
        ++gGameWorldFreezeCount;
        gPlayerCollisionType = 20;
        gPlayerPlayerFaceActionsDamageStateFlagSlot4 = 1;
        *damageTimer = 90;
        if (player_play_voice_clip_if_enabled(85) == 0)
            gPlayerVoicePlaybackDelay = 118;
        player_reset_powerups(reinterpret_cast<GXObject *>(gPlayerObject));
    }
}
}

// --- player_decrement_bubble_count ---
// Unsigned expresses the observed 32-bit wraparound; original source signedness is unknown.
extern "C" void player_decrement_bubble_count(void) {
    --gNumPlayerBubbles;
}

extern "C" void player_decrement_bubble_count_init(GXObject *object, int unused) {
    (void)object;
    (void)unused;
    player_decrement_bubble_count();
}

// --- player_do_it ---
extern "C" {

extern int gPlayerDamageActionFrameByState[];

GXObject *gPlayerFaceDamageProxyA;
GXObject *gPlayerFaceDamageProxyB;
GXObject *gPlayerBodyDamageProxyA;
GXObject *gPlayerBodyDamageProxyB;

extern int gPlayerCurrentState;

int gPlayerWallBounceVelocity;
void player_commit_pending_swallow(void);
void PlayerDoit2(GXObject *);

struct GXObFrame;
GXObFrame *GOB_GetCurrentFrame(GXObject *);
void M1_GoToMap(void);
void player_load_state_collision_parameters(GXObject *);
}

extern "C" void PlayerDoIt(GXObject *player) {
    int hotspotOffsetX;
    int hotspotOffsetY;
    unsigned int flags;
    int i;
    player->gob_xold = player->gob_xpos;
    player->gob_yold = player->gob_ypos;
    player->gob_oldFlags = player->gob_flags;
    player->gob_oldGroup = player->gob_currentFrameGroup;
    player->gob_oldIndex = player->gob_currentFrameIndex;
    player->gob_leftEdge = 0;
    player->gob_rightEdge = 0;
    player->gob_topEdge = 0;
    player->gob_bottomEdge = 0;
    flags = player->gob_flags2;
    flags = (((flags * 2u) ^ flags) & 0x200u) ^ flags;
    player->gob_flags2 = flags;
    player->gob_flags2 = flags & 0xfffffeffu;
    i = gEatenObjectQueue[2];
    gPlayerPlayerSideCrawlAttacksStateFlag = 0;
    gPlayerPlayerStopFallTongueStateStateFlag = 0;
    if (gGameWorldFreezeCount == 0 && gPlayerCollisionType == 0) {
        if ((gCurrentLevelIndex != 0x44 && gPlayerHitPointCount <= 0) || gPlayerBonusLevelDamageOccurred != 0) {
            M1_GoToMap();
        } else {
            if (gPlayerPlayerFaceActionsDamageStateFlagSlot4 == 0) {
                if (gPlayerPendingPickupType != -1) {
                    gPlayerPickupSelector = gPlayerPendingPickupType;
                    gPlayerPendingContactHudIcon = -1;
                    gPlayerPendingPickupType = -1;
                    gPlayerSwallowedObjectPending = 1;
                    player_commit_pending_swallow();
                }
            } else {
                gPlayerPlayerFaceActionsDamageStateFlagSlot4 = 0;
                if (gEatenObjectQueue[0] >= 0) {
                    gPlayerPickupSelector = gEatenObjectQueue[0];
                    gEatenObjectQueue[0] = gEatenObjectQueue[1];
                    gEatenObjectQueue[2] = -1;
                    gEatenObjectQueue[1] = i;
                    gPlayerSwallowedObjectPending = 1;
                    player_commit_pending_swallow();
                }
            }
            if (player_initialization_state != 0 && gPlayerPlayerFaceActionsDamageStateFlagSlot3 == 0 &&
                player->gob_yVel >= 0) {
                gPlayerPlayerFaceActionsDamageStateFlagSlot3 = 1;
                if (player->gob_state < 3 || player->gob_state > 5)
                    player->gob_newState = 0x53;
                else
                    player->gob_newState = 0x54;
            }
            if (gPlayerDamageRecoveryTimer < 0) {
                gPlayerDamageRecoveryTimer = 100;
                i = UTL_ReallyRandom(7);
                VSIT_PlayVoiceSituation(gPlayerDamageActionFrameByState[i]);
            } else {
                --gPlayerDamageRecoveryTimer;
            }
            PlayerDoit2(player);
            if (gPlayerCollisionTileResolutionLethalContactsState != 0 &&
                (kPlayerMotionStateFlags[player->gob_state] & 1) != 0) {
                if (GOB_GetCurrentFrame(player) == nullptr)
                    player->gob_currentFrameIndex = 0;
                reinterpret_cast<unsigned char *>(&gInputControllers)[0x0f] = 0;
                reinterpret_cast<unsigned char *>(&gInputControllers)[0x10] = 0;
                reinterpret_cast<unsigned char *>(&gInputControllers)[0x11] = 0;
                reinterpret_cast<unsigned char *>(&gInputControllers)[0x12] = 0;
                reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] = 0;
                reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] = 0;
                reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] = 0;
                reinterpret_cast<unsigned char *>(&gInputControllers)[0x17] = 0;
                PlayerDoit2(player);
            }
            player_initialization_state = 0;
        }
        gPlayerCurrentState = player->gob_state;
    }
    gPlayerPlayerFaceSupportTransitionsPointerSlot2 = 0;
    gPlayerPlayerFaceSupportTransitionsPointer = 0;
    gPlayerPlayerSideCrawlPointer = 0;
    gPlayerOb271StateFlag = 0;
    gPlayerPlayerFaceActionsDamageStateFlagSlot2 = 0;
    gPlayerWallBounceVelocity = 0;
    gPlayerPlatformContactState = (kPlayerMotionStateFlags[player->gob_state] & 0xf0000000) == 0x30000000;
    if (gPlayerPlayerSideCrawlAttacksStateFlag == 0) {
        if (gPlayerBodyDamageProxyA->collide_node<void>() != nullptr) {
            CLD_SetObjectCollisionType(gPlayerBodyDamageProxyA, 0);
            if (gPlayerBodyDamageProxyB->collide_node<void>() != nullptr)
                CLD_SetObjectCollisionType(gPlayerBodyDamageProxyB, 0);
        }
    } else {
        if (GOB_GetHotSpot(player, 0, 0, &hotspotOffsetX, &hotspotOffsetY)) {
            if (gPlayerBodyDamageProxyA->collide_node<void>() == nullptr)
                CLD_SetObjectCollisionType(gPlayerBodyDamageProxyA, 2);
            gPlayerBodyDamageProxyA->gob_xpos = player->gob_xpos + hotspotOffsetX;
            gPlayerBodyDamageProxyA->gob_ypos = player->gob_ypos + hotspotOffsetY;
        }
        if (GOB_GetHotSpot(player, 0, 1, &hotspotOffsetX, &hotspotOffsetY)) {
            if (gPlayerBodyDamageProxyB->collide_node<void>() == nullptr)
                CLD_SetObjectCollisionType(gPlayerBodyDamageProxyB, 2);
            gPlayerBodyDamageProxyB->gob_xpos = player->gob_xpos + hotspotOffsetX;
            gPlayerBodyDamageProxyB->gob_ypos = player->gob_ypos + hotspotOffsetY;
        }
    }
    if ((kPlayerMotionStateFlags[player->gob_state] & 0x80) == 0) {
        if (gPlayerFaceDamageProxyA->collide_node<void>() != nullptr) {
            CLD_SetObjectCollisionType(gPlayerFaceDamageProxyA, 0);
            if (gPlayerFaceDamageProxyB->collide_node<void>() != nullptr)
                CLD_SetObjectCollisionType(gPlayerFaceDamageProxyB, 0);
        }
    } else {
        if (GOB_GetHotSpot(player, 0, 0, &hotspotOffsetX, &hotspotOffsetY)) {
            if (gPlayerFaceDamageProxyA->collide_node<void>() == nullptr)
                CLD_SetObjectCollisionType(gPlayerFaceDamageProxyA, 2);
            gPlayerFaceDamageProxyA->gob_xpos = player->gob_xpos + hotspotOffsetX;
            gPlayerFaceDamageProxyA->gob_ypos = player->gob_ypos + hotspotOffsetY;
        }
        if (GOB_GetHotSpot(player, 0, 1, &hotspotOffsetX, &hotspotOffsetY)) {
            if (gPlayerFaceDamageProxyB->collide_node<void>() == nullptr)
                CLD_SetObjectCollisionType(gPlayerFaceDamageProxyB, 2);
            gPlayerFaceDamageProxyB->gob_xpos = player->gob_xpos + hotspotOffsetX;
            gPlayerFaceDamageProxyB->gob_ypos = player->gob_ypos + hotspotOffsetY;
        }
    }
    player_load_state_collision_parameters(player);
    if (player->gob_f114 == -1)
        player->gob_f110 = 0;
    player->gob_f114 = -1;
}

// --- player_doit2 ---
typedef struct MapInfo {
    int f0;
    int width;
    int height;
} MapInfo;
typedef struct Level {
    int f0;
    MapInfo *map;
} Level;
typedef void (*StateFunc)(GXObject *);

extern "C" {

extern StateFunc gPlayerFaceActionHandlerByState[];
extern StateFunc gPlayerFaceActionParameterByState[];

extern int gPlayerDamageEffectBurstsRemaining;
extern int gPlayerDamageEffectCooldown;
void M1_GoToMap(void);
int TILES_CheckHorizForcedScroll(GXObject *, int (*)(GXObject *, unsigned char *));
int TILES_CheckVertForcedScroll(GXObject *, int (*)(GXObject *, unsigned char *));

void PlayerDoit2(GXObject *player) {
    int cameraDelta;
    gPlayerPlayerFaceActionsDamageStateFlag = 0;
    gPlayerKnockbackState = 0;
    gPlayerDamageRecoveryState = 0;
    gPlayerDamageAnimationState = 0;
    gPlayerDamageState = 0;
    if (gLevelStartDoorId <= 0 && gLevelSelectedDestinationIndex < 0) {
        if (gPlayerPendingStartDoorId > 0) {
            gLevelStartDoorId = gPlayerPendingStartDoorId;
            gLevelSelectedDestinationIndex = gCurrentLevelIndex;
        }
        if (gPlayerPendingDestinationIndex >= 0)
            gLevelSelectedDestinationIndex = gPlayerPendingDestinationIndex;
        gPlayerPendingFaceActionState = gPlayerPendingLevelEntryMode;
        gPlayerPendingLevelEntryMode = -1;
    }
    if (gPlayerPendingFaceActionState >= 0) {
        switch (gPlayerPendingFaceActionState) {
        case 0:
        case 2:
        case 3:
            player->gob_newState = 2;
            break;
        case 1:
            M1_GoToMap();
            break;
        case 4:
            gLevelSelectedDestinationIndex = (gLevelEntryMetadataTable[gCurrentLevelIndex].info & 0xf) + 0x30;
            player->gob_newState = 2;
            break;
        }
        gPlayerPendingLevelExitType = gPlayerPendingFaceActionState;
        gPlayerPendingFaceActionState = -1;
    }
    if (gPlayerPlayerFaceActionsDamageStateFlagSlot2 && gPlayerOb271StateFlagSlot3 &&
        !(kPlayerMotionStateFlags[player->gob_state] & 0x10))
        player->gob_newState = 0x56;
    if (player->gob_newState >= 0) {
        player->set_load_data(gScriptCurrentGlob);
        gPlayerFaceActionHandlerByState[player->gob_newState](player);
        player->gob_newState = -1;
    } else {
        gPlayerFaceActionParameterByState[player->gob_state](player);
    }
    TILES_CheckHorizForcedScroll(player, nullptr);
    TILES_CheckVertForcedScroll(player, nullptr);
    if (gObject259CameraScrollOffset) {
        cameraDelta = player->gob_xpos - gCameraXPosition;
        if (cameraDelta < -0x140000 || cameraDelta > 0x1540000)
            PlayerKill();
    }
    if (gCameraPlayerVerticalOffset) {
        cameraDelta = player->gob_ypos - gCameraYPosition;
        if (cameraDelta < -0x140000 || cameraDelta > 0x1040000)
            PlayerKill();
    }
    if ((player->gob_flags2 & 0x100) && !(gGameFrameCounter & 0x7f)) {
        VSIT_PlayVoiceSituation(0x51);
        VFX_Play(0x51);
    }
    if (gPlayerDamageEffectBurstsRemaining) {
        if (!gPlayerDamageEffectCooldown) {
            gPlayerDamageEffectCooldown = 3;
            gPlayerDamageEffectBurstsRemaining--;
            EFECT_AddPuff(player->gob_xpos, player->gob_ypos, player->gob_flags & 0x80000000, player->gob_angle,
                          player->gob_flags & 0xf);
        }
        gPlayerDamageEffectCooldown--;
    }
    if (player->gob_xpos < 0 || player->gob_xpos >= gex::map_width(*gBlockAnims))
        player->gob_xpos = gex::map_width(*gBlockAnims) - 1;
    if (player->gob_ypos >= gex::map_height(*gBlockAnims))
        player->gob_ypos = gex::map_height(*gBlockAnims) - 1;
}
}

// --- player_face_skew ---
extern "C" {
extern "C" void PlayerFaceSkew() {}
}

// --- player_face_spin ---
extern "C" {

void player_follow_best_face_crawl_support(GXObject *);
void InitPlayerFaceCrawlToAir(GXObject *);
void InitPlayerFaceTongueLash(GXObject *);
void InitPlayerFaceSpinAround(GXObject *);

void PlayerFaceSpin(GXObject *player) {
    int angle;
    int step;

    player_follow_best_face_crawl_support(player);

    if (gPlayerButtonUnk10 != 0 || reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) {
        InitPlayerFaceCrawlToAir(player);
        return;
    }

    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] != 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] == 0) {
        InitPlayerFaceTongueLash(player);
        return;
    }

    gPlayerPlayerSideCrawlAttacksStateFlag = 1;

    angle = player->gob_work0 + 0x8000;
    player->gob_work0 = angle;
    if (angle >= 0x10000) {
        player->gob_work0 = angle - 0x10000;

        step = player->gob_currentFrameIndex + 1;
        player->gob_currentFrameIndex = step;
        if (step > 2) {
            InitPlayerFaceSpinAround(player);
        } else {
            PlayerBreakSomething(player);
        }
    }

    gPlayerPlayerFaceActionsDamageStateFlag = 1;
}
}

// --- player_face_spin_around ---
extern "C" {

void player_follow_best_face_crawl_support(GXObject *);
void InitPlayerFaceTongueLash(GXObject *);
void InitPlayerFaceCrawlToAir(GXObject *);
void InitPlayerFaceUnspin(GXObject *);

void PlayerFaceSpinAround(GXObject *player) {
    player_follow_best_face_crawl_support(player);
    if (gPlayerButtonUnk10 != 0 || reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) {
        player->gob_xpos = player->gob_work4;
        player->gob_ypos = player->gob_work5;
        player->gob_angle = (player->gob_angle + 0x200000) & 0xc00000;
        player->gob_angle = player_get_face_crawl_input_angle(player);
        InitPlayerFaceCrawlToAir(player);
        return;
    }

    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] != 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] == 0) {
        player->gob_xpos = player->gob_work4;
        player->gob_ypos = player->gob_work5;
        player->gob_angle = (player->gob_angle + 0x200000) & 0xc00000;
        player->gob_angle = player_get_face_crawl_input_angle(player);
        InitPlayerFaceTongueLash(player);
        return;
    }

    gPlayerPlayerSideCrawlAttacksStateFlag = 1;
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x06] == 0)
        player->gob_work3 = 1;

    player->gob_angle += (player->gob_flags & 0x80000000u) ? 0x3c0000 : -0x3c0000;
    player->gob_angle &= 0xff0000;
    if (++player->gob_work0 > 8) {
        player->gob_work0 = 0;
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x06] == 0 || player->gob_work3 == 0) {
            player->gob_xpos = player->gob_work4;
            player->gob_ypos = player->gob_work5;
            InitPlayerFaceUnspin(player);
            return;
        }
        player->gob_work3 = 0;
        if (++player->gob_work1 == 3) {
            player->gob_currentFrameIndex = 4;
            gPlayerVoicePlaybackDelay = 0x6a;
        } else
            gPlayerVoicePlaybackDelay = 0x67;
        PlayerBreakSomething(player);
    }
    gPlayerPlayerFaceActionsDamageStateFlag = 1;
    return;
}
}

// --- player_face_stick ---
extern "C" {

void player_follow_best_face_crawl_support(GXObject *);
void InitPlayerFaceCrawlToAir(GXObject *);
void InitPlayerFaceTongueLash(GXObject *);
void InitPlayerFaceSpin(GXObject *);
void InitPlayerFaceTurn(GXObject *);
int player_has_full_face_crawl_support_bottom(GXObject *);
void PlayerFaceStick(GXObject *gob) {
    int animSpeed;
    int dy;
    int oldy;
    int moved;
    int animationIncrement;
    int movementSpeed;
    int frameDirection;
    int dx;
    int oldx;
    player_follow_best_face_crawl_support(gob);
    if (!player_check_face_crawl_support(reinterpret_cast<void **>(gob))) {
        InitPlayerFaceCrawlToAir(gob);
        return;
    }
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] &&
        !reinterpret_cast<unsigned char *>(&gInputControllers)[2]) {
        InitPlayerFaceCrawlToAir(gob);
        return;
    }
    if (!reinterpret_cast<unsigned char *>(&gInputControllers)[0x13]) {
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x15]) {
            InitPlayerFaceSpin(gob);
            return;
        }
        moved = 0;
        dx = 0;
        dy = 0;
        frameDirection = 0;
        animationIncrement = 0;
        movementSpeed = reinterpret_cast<unsigned char *>(&gInputControllers)[8] ? 0x70000 : 0x50000;
        animSpeed = reinterpret_cast<unsigned char *>(&gInputControllers)[8] ? 0xd000 : 0xb000;
        if (gob->gob_angle == 0) {
            if (reinterpret_cast<unsigned char *>(&gInputControllers)[2]) {
                moved = 1;
                frameDirection = 1;
                animationIncrement = animSpeed;
                if (reinterpret_cast<unsigned char *>(&gInputControllers)[0])
                    dx = dy = movementSpeed * 2 / -3;
                else if (reinterpret_cast<unsigned char *>(&gInputControllers)[1]) {
                    dx = movementSpeed * 2 / 3;
                    dy = movementSpeed * 2 / -3;
                } else
                    dy = -movementSpeed;
            } else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0] ||
                       reinterpret_cast<unsigned char *>(&gInputControllers)[1])
                InitPlayerFaceTurn(gob);
            else if (reinterpret_cast<unsigned char *>(&gInputControllers)[3]) {
                moved = 1;
                animationIncrement = animSpeed;
                frameDirection = -1;
                if (reinterpret_cast<unsigned char *>(&gInputControllers)[0]) {
                    dx = movementSpeed * 2 / -3;
                    dy = movementSpeed * 2 / 3;
                } else if (reinterpret_cast<unsigned char *>(&gInputControllers)[1])
                    dx = dy = movementSpeed * 2 / 3;
                else
                    dy = movementSpeed;
            } else
                moved = 1;
        } else if (gob->gob_angle == 0x400000) {
            if (reinterpret_cast<unsigned char *>(&gInputControllers)[1]) {
                moved = 1;
                frameDirection = 1;
                animationIncrement = animSpeed;
                if (reinterpret_cast<unsigned char *>(&gInputControllers)[2]) {
                    dx = movementSpeed * 2 / 3;
                    dy = movementSpeed * 2 / -3;
                } else if (reinterpret_cast<unsigned char *>(&gInputControllers)[3])
                    dx = dy = movementSpeed * 2 / 3;
                else
                    dx = movementSpeed;
            } else if (reinterpret_cast<unsigned char *>(&gInputControllers)[2] ||
                       reinterpret_cast<unsigned char *>(&gInputControllers)[3])
                InitPlayerFaceTurn(gob);
            else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0]) {
                moved = 1;
                animationIncrement = animSpeed;
                frameDirection = -1;
                if (reinterpret_cast<unsigned char *>(&gInputControllers)[2])
                    dx = dy = movementSpeed * 2 / -3;
                else if (reinterpret_cast<unsigned char *>(&gInputControllers)[3]) {
                    dx = -movementSpeed;
                    dy = movementSpeed * 2 / 3;
                } else
                    dx = -movementSpeed;
            } else
                moved = 1;
        } else if (gob->gob_angle == 0x800000) {
            if (reinterpret_cast<unsigned char *>(&gInputControllers)[3]) {
                moved = 1;
                animationIncrement = animSpeed;
                frameDirection = 1;
                if (reinterpret_cast<unsigned char *>(&gInputControllers)[0]) {
                    dx = movementSpeed * 2 / -3;
                    dy = movementSpeed * 2 / 3;
                } else if (reinterpret_cast<unsigned char *>(&gInputControllers)[1])
                    dx = dy = movementSpeed * 2 / 3;
                else
                    dy = movementSpeed;
            } else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0] ||
                       reinterpret_cast<unsigned char *>(&gInputControllers)[1])
                InitPlayerFaceTurn(gob);
            else if (reinterpret_cast<unsigned char *>(&gInputControllers)[2]) {
                moved = 1;
                animationIncrement = animSpeed;
                frameDirection = -1;
                if (reinterpret_cast<unsigned char *>(&gInputControllers)[0])
                    dx = dy = movementSpeed * 2 / -3;
                else if (reinterpret_cast<unsigned char *>(&gInputControllers)[1]) {
                    dx = movementSpeed * 2 / 3;
                    dy = movementSpeed * 2 / -3;
                } else
                    dy = -movementSpeed;
            } else
                moved = 1;
        } else if (gob->gob_angle == 0xc00000) {
            if (reinterpret_cast<unsigned char *>(&gInputControllers)[0]) {
                moved = 1;
                animationIncrement = animSpeed;
                frameDirection = 1;
                if (reinterpret_cast<unsigned char *>(&gInputControllers)[2])
                    dx = dy = movementSpeed * 2 / -3;
                else if (reinterpret_cast<unsigned char *>(&gInputControllers)[3]) {
                    dx = movementSpeed * 2 / -3;
                    dy = movementSpeed * 2 / 3;
                } else
                    dx = -movementSpeed;
            } else if (reinterpret_cast<unsigned char *>(&gInputControllers)[2] ||
                       reinterpret_cast<unsigned char *>(&gInputControllers)[3])
                InitPlayerFaceTurn(gob);
            else if (reinterpret_cast<unsigned char *>(&gInputControllers)[1]) {
                moved = 1;
                animationIncrement = animSpeed;
                frameDirection = -1;
                if (reinterpret_cast<unsigned char *>(&gInputControllers)[2]) {
                    dx = movementSpeed * 2 / 3;
                    dy = movementSpeed * 2 / -3;
                } else if (reinterpret_cast<unsigned char *>(&gInputControllers)[3])
                    dx = dy = movementSpeed * 2 / 3;
                else
                    dx = movementSpeed;
            } else
                moved = 1;
        } else
            InitPlayerFaceTurn(gob);
        if (!moved)
            return;
        if (!dx && !dy) {
            if (gob->gob_currentFrameGroup != 0x48) {
                gob->gob_currentFrameGroup = 0x48;
                gob->gob_currentFrameIndex = 0;
                gob->gob_work0 = 0;
            }
            gob->gob_work0 += 0x4000;
            if (gob->gob_work0 > 0x10000) {
                gob->gob_work0 -= 0x10000;
                gob->gob_currentFrameIndex++;
            }
        } else {
            oldx = gob->gob_xpos;
            oldy = gob->gob_ypos;
            if (gob->gob_currentFrameGroup != 0x43) {
                gob->gob_currentFrameGroup = 0x43;
                gob->gob_currentFrameIndex = 0;
                gob->gob_work0 = 0;
            }
            if (dx > 0) {
                gob->gob_xpos += dx;
                if (!player_has_full_face_crawl_support_right(reinterpret_cast<GXObject *>(gob)))
                    gob->gob_xpos = oldx;
            } else if (dx < 0) {
                gob->gob_xpos += dx;
                if (!player_has_full_face_crawl_support_left(reinterpret_cast<GXObject *>(gob)))
                    gob->gob_xpos = oldx;
            }
            if (dy > 0) {
                gob->gob_ypos += dy;
                if (!player_has_full_face_crawl_support_bottom(gob))
                    gob->gob_ypos = oldy;
            } else if (dy < 0) {
                gob->gob_ypos += dy;
                if (!player_has_full_face_crawl_support_top(reinterpret_cast<GXObject *>(gob)))
                    gob->gob_ypos = oldy;
            }
            if (gob->gob_xpos != oldx || gob->gob_ypos != oldy) {
                gob->gob_work0 += animationIncrement;
                if (gob->gob_work0 > 0x10000) {
                    gob->gob_work0 -= 0x10000;
                    gob->gob_currentFrameIndex += frameDirection;
                    if (gob->gob_currentFrameIndex < 0)
                        gob->gob_currentFrameIndex = 7;
                }
            }
        }
        gPlayerPlayerFaceActionsDamageStateFlag = 1;
    } else
        InitPlayerFaceTongueLash(gob);
}
}

// --- player_face_swallow ---
extern "C" {
void player_commit_pending_swallow(void);
extern void InitPlayerFaceCrawlToAir(GXObject *);
extern void player_follow_best_face_crawl_support(GXObject *);

void PlayerFaceSwallow(GXObject *player) {
    if ((reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] != 0 ||
         reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] == 0) {
        player_commit_pending_swallow();
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) {
            InitPlayerFaceCrawlToAir(player);
            return;
        }
        InitPlayerDuckSpin(player);
        return;
    }
    player_follow_best_face_crawl_support(player);
    player->gob_work0 = player->gob_work0 + 1;
    if (player->gob_work0 >= 3) {
        player->gob_work0 = 0;
        player->gob_currentFrameIndex = player->gob_currentFrameIndex + 1;
        if (player->gob_currentFrameIndex > 3) {
            player_commit_pending_swallow();
            InitPlayerFaceStick(player);
        }
    }
}
}

// --- player_face_tongue_lash ---
extern "C" {
void player_follow_best_face_crawl_support(GXObject *);
void player_clear_tongue_lash_flag(void);
void InitPlayerFaceSwallow(GXObject *);
void player_state_tongue_lash(GXObject *);
void InitPlayerFaceCrawlToAir(GXObject *);
void InitPlayerFaceSpin(GXObject *);

void PlayerFaceTongueLash(GXObject *player) {
    if ((reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] != 0 ||
         reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] == 0) {
        player_clear_tongue_lash_flag();
        if (current_rider_object != 0) {
            InitPlayerFaceSwallow(player);
            return;
        }
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) {
            InitPlayerFaceCrawlToAir(player);
            return;
        }
        InitPlayerFaceSpin(player);
        return;
    }

    player_follow_best_face_crawl_support(player);
    int val = player->gob_work0 + 0x8000;
    player->gob_work0 = val;
    if (val >= 0x10000) {
        player->gob_work0 = val - 0x10000;
        int frame = player->gob_currentFrameIndex + 1;
        player->gob_currentFrameIndex = frame;
        if (frame > 8) {
            player_clear_tongue_lash_flag();
            if (current_rider_object != 0) {
                InitPlayerFaceSwallow(player);
                return;
            }
            InitPlayerFaceStick(player);
            return;
        }
        player_state_tongue_lash(player);
    }
    gPlayerPlayerFaceActionsDamageStateFlag = 1;
    player_position_caught_object_at_mouth(player);
}
}
