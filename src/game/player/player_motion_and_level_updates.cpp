#include "gex/game/collision_api.h"
#include "gex/game/object_api.h"
#include "gex/game/globals.h"
#include "gex/game/level_api.h"
#include "gex/game/player_api.h"
#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/engine/audio_api.h"
#include "gex/engine/debug.h"
#include "gex/game/level_entry.h"
#include "gex/game/object.h"
#include "gex/game/collision.h"
#include "gex/engine/spatial_sound.h"
#include "gex/engine/quarter_sine.h"
#include "gex/engine/script_api.h"

// --- player_try_land_on_contour ---
typedef struct GexTileStruct GexTileStruct;
extern "C" {
int GOB_LandedOnContours(GXObject *, int);
int player_try_land_on_contour(GXObject *player, int) {
    AngleEdges box;
    int landed;
    int targetOffset;
    int savedAngle;
    int probeOffset;
    int offsetStep;
    targetOffset = 0;
    savedAngle = player->gob_angle;
    player->gob_angle = 0;
    if (CLD_ComputeAngleEdges(player, &box))
        targetOffset = box.bottom - player->gob_ypos;
    player->gob_angle = savedAngle;
    probeOffset = player->gob_yold - player->gob_ypos + gPlayerSideJumpVelocity;
    gPlayerSideJumpVelocity = targetOffset;
    offsetStep = -0x60000;
    if (probeOffset < targetOffset)
        offsetStep = 0x60000;
    do {
        probeOffset += offsetStep;
        if (offsetStep > 0) {
            if (probeOffset > targetOffset)
                probeOffset = targetOffset;
        } else if (probeOffset < targetOffset)
            probeOffset = targetOffset;
        landed = GOB_LandedOnContours(player, probeOffset);
        if (landed) {
            player->gob_ypos += probeOffset;
            if (player->gob_yVel >= 0)
                draw_character(gBlockAnims, reinterpret_cast<GXObject *>(player));
            break;
        }
    } while (probeOffset != targetOffset);
    if (landed) {
        gPlayerVoicePlaybackDelay = 0x81;
        gPlayerBounceVelocityIndex = 0;
    }
    return landed;
}
}

// --- player_try_spawn_bubble ---
extern "C" {

void bubble_update_animation_and_motion(GXObject *);
void player_try_spawn_bubble(GXObject *player) {
    unsigned int randomValue;
    GXObject *bubble;
    if (gPlayerBubbleGlob != nullptr) {
        randomValue = UTL_ReallyRandom32();
        if ((randomValue & 3) == 0) {
            bubble = GOB_AddObject(0x5c, player->gob_xpos, player->gob_ypos + 0x40000, gPlayerBubbleGlob);
            if (bubble != nullptr) {
                bubble->set_draw_fn(&bubble_update_animation_and_motion);
                if ((gGameFrameCounter & 0xf) == 0) {
                    VFX_Play(0x19);
                }
                GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(bubble),
                                             reinterpret_cast<GXObject *>(player));
            }
        }
    }
}
}

// --- player_update_horizontal_motion ---
extern "C" {

extern int32_t player_apply_tile_motion_effects_once_per_frame(GXObject *);
extern int collision_classify_player_wall_contact(GXObject *);
void player_update_horizontal_motion(GXObject *gob) {
    int divisor;
    gob->gob_xVel += gob->gob_xAccl;
    if (gob->gob_xVel < 0) {
        if (gob->gob_xAccl == 0 && (kPlayerMotionStateFlags[gob->gob_state] & 0x40)) {
            gob->gob_xVel += 0x2000;
            if (gob->gob_xVel > 0)
                gob->gob_xVel = 0;
        }
        if (gob->gob_xVel < -gob->gob_maxxVel)
            gob->gob_xVel = -gob->gob_maxxVel;
    } else if (gob->gob_xVel > 0) {
        if (gob->gob_xAccl == 0 && (kPlayerMotionStateFlags[gob->gob_state] & 0x40)) {
            gob->gob_xVel -= 0x2000;
            if (gob->gob_xVel < 0)
                gob->gob_xVel = 0;
        }
        if (gob->gob_xVel > gob->gob_maxxVel)
            gob->gob_xVel = gob->gob_maxxVel;
    }
    player_apply_tile_motion_effects_once_per_frame(gob);
    player_apply_horizontal_target_correction(gob);
    divisor = collision_classify_player_wall_contact(gob);
    if (divisor)
        gob->gob_xpos += gob->gob_xVel / divisor;
    else
        gob->gob_xpos += gob->gob_xVel;
}
}

// --- player_update_level_entry_transition ---
extern "C" {

extern int gPlayerLevelExitRemoteFrames[];
}

extern "C" void player_update_level_entry_transition(GXObject *player) {
    int frameIndex;
    int imageId;
    int frameAccumulator;

    frameIndex = player->gob_work0 - 1;
    player->gob_work0 = frameIndex;
    if (frameIndex < 0) {
        gObject307FadeSuppressed = 0;
        InitPlayerFalling(reinterpret_cast<void **>(player));
        return;
    }

    imageId = gPlayerLevelExitRemoteFrames[frameIndex];
    player->gob_work0 = frameIndex - 1;
    gLevelExitTelevisionWidth = imageId;
    gLevelExitTelevisionHeight = imageId;
    gPlayerLevelTransitionOffsetX += player->gob_work4;
    gPlayerLevelTransitionOffsetY += player->gob_work5;

    frameAccumulator = player->gob_work1 + 0x5556;
    player->gob_work1 = frameAccumulator;
    if (frameAccumulator >= 0x10000) {
        player->gob_work1 = frameAccumulator - 0x10000;
        player->gob_currentFrameIndex++;
    }
}

// --- player_update_level_exit_transition ---
extern "C" {

extern int gPlayerLevelEntryRemoteFrames[];
extern unsigned char gPlayerRemoteCollectionMaskByType[];

void player_update_level_exit_transition(GXObject *gob) {
    unsigned int *remoteEntry;
    int remoteKind;
    int imageId;
    gob->gob_work2 += 0x5556;
    if (gob->gob_work2 >= 0x10000) {
        gob->gob_work2 -= 0x10000;
        gob->gob_currentFrameIndex++;
    }
    int levelIndex = gob->gob_work0;
    imageId = gPlayerLevelEntryRemoteFrames[levelIndex];
    if (!imageId) {
        if (gPlayerPendingLevelExitType == 4) {
            gGameLevelFlowState = 5;
            remoteEntry = object256_draw_palette_table;
            do {
                remoteKind = *remoteEntry & 0xff;
                if (remoteKind >= 0 && remoteKind <= 2)
                    gRemotesGained[gCurrentLevelIndex] |= gPlayerRemoteCollectionMaskByType[remoteKind];
                remoteEntry++;
            } while (remoteEntry < object256_draw_palette_table + 6);
            if (gRemotesGained[gCurrentLevelIndex] >> 4 == (gRemotesGained[gCurrentLevelIndex] & 0xf))
                gLevelRemoteCollectionFlags[gCurrentLevelIndex] |= 2;
        } else if (gLevelEntryMetadataTable[gLevelSelectedDestinationIndex].info & 0x80)
            gGameLevelFlowState = 2;
        else {
            if (gLevelSelectedDestinationIndex == 47 || gLevelSelectedDestinationIndex == 61)
                gLevelSelectedDestinationIndex = gCurrentLevelIndex;
            gGameLevelFlowState = 3;
        }
        if (gCurrentLevelIndex != gLevelSelectedDestinationIndex) {
            gCurrentLevelIndex = gLevelSelectedDestinationIndex;
            gLevelTransitionRequested = 1;
        } else
            gLevelTransitionRequested = 3;
    } else {
        gob->gob_xScale -= 0x400;
        gob->gob_yScale -= 0x400;
        gob->gob_work0 = levelIndex + 1;
        gLevelExitTelevisionWidth = imageId;
        gLevelExitTelevisionHeight = imageId;
        gPlayerLevelTransitionOffsetX += gob->gob_work4;
        gPlayerLevelTransitionOffsetY += gob->gob_work5;
    }
}
}

// --- player_update_tongue_lash ---
extern "C" {

extern int gPlayerTileImpactObjectTypes[4], gPlayerTileImpactSoundIds[4], gPlayerTileImpactBounceAngles[4];
extern int gPlayerTileImpactAnimationIndex;

GXObject *GOB_AddObject(int, int, int, void *);

void player_init_tongue_projectile_motion(GXObject *, GXObject *);
void CLD_AddObjectCollision(GXObject *, int *, int *, int *);
int math_multiply_fixed_16_16(int, int);
}
#define Q(a)                                                                                                           \
    ((a) > 128 ? -((a) - 128 > 64 ? gex::quarter_sine(256, -(a)) : gex::quarter_sine(-128, (a)))                       \
               : ((a) > 64 ? gex::quarter_sine(128, -(a)) : gex::quarter_sine(0, (a))))
#define S(a) ((a) < 0 ? -(-(a) > 256 ? Q((-(a)) % 256) : Q(-(a))) : ((a) > 256 ? Q((a) % 256) : Q(a)))
#define C(a)                                                                                                           \
    ((a) + 64 < 0                                                                                                      \
         ? -(-((a) + 64) > 256                                                                                         \
                 ? Q((-((a) + 64)) % 256)                                                                              \
                 : (-((a) + 64) > 128                                                                                  \
                        ? -(-((a) + 64) - 128 > 64 ? gex::quarter_sine(320, (a)) : gex::quarter_sine(-192, -(a)))      \
                        : (-((a) + 64) > 64 ? gex::quarter_sine(192, (a)) : gex::quarter_sine(-64, -(a)))))            \
         : ((a) + 64 > 256                                                                                             \
                ? Q(((a) + 64) % 256)                                                                                  \
                : ((a) + 64 > 128                                                                                      \
                       ? -((a) + 64 - 128 > 64 ? gex::quarter_sine(192, -(a)) : gex::quarter_sine(-64, (a)))           \
                       : ((a) + 64 > 64 ? gex::quarter_sine(64, -(a)) : gex::quarter_sine(64, (a))))))
extern "C" void player_state_tongue_lash(GXObject *player) {
    int hotspotX, hotspotY;
    if (gPlayerPlayerStateFlag != 0) {
        if (gPlayerPlayerMotionLevelUpdatesPointer != 0 && GOB_GetHotSpot(player, 3, 0, &hotspotX, &hotspotY)) {
            GXObject *projectile = static_cast<GXObject *>(gPlayerPlayerMotionLevelUpdatesPointer);
            projectile->gob_xpos = player->gob_xpos + hotspotX;
            projectile = static_cast<GXObject *>(gPlayerPlayerMotionLevelUpdatesPointer);
            projectile->gob_ypos = player->gob_ypos + hotspotY;
            projectile = static_cast<GXObject *>(gPlayerPlayerMotionLevelUpdatesPointer);
            player_init_tongue_projectile_motion(player, projectile);
            projectile = static_cast<GXObject *>(gPlayerPlayerMotionLevelUpdatesPointer);
            projectile->gob_doit = projectile->gob_saved_doit;
            projectile = static_cast<GXObject *>(gPlayerPlayerMotionLevelUpdatesPointer);
            projectile->gob_draw = projectile->gob_saved_draw;
            projectile = static_cast<GXObject *>(gPlayerPlayerMotionLevelUpdatesPointer);
            projectile->gob_clid = projectile->gob_saved_clid;
            projectile = static_cast<GXObject *>(gPlayerPlayerMotionLevelUpdatesPointer);
            projectile->gob_flags = static_cast<uint32_t>(projectile->gob_extra100[3]);
            projectile = static_cast<GXObject *>(gPlayerPlayerMotionLevelUpdatesPointer);
            CLD_AddObjectCollision(projectile,
                                   reinterpret_cast<int *>(static_cast<intptr_t>(projectile->gob_collidePriority)),
                                   reinterpret_cast<int *>(static_cast<intptr_t>((projectile->gob_flags & 0xf00) >> 8)),
                                   static_cast<int *>(projectile->gob_checkClid));
            projectile = static_cast<GXObject *>(gPlayerPlayerMotionLevelUpdatesPointer);
            projectile->gob_flags2 |= 8;
            gPlayerPlayerMotionLevelUpdatesPointer = 0;
            SND_PlayObSound(player, 0x6e, 0x80, 0x60);
        }
    } else if (gCurrentLevelIsBonus == 0 && gPlayerTileCollisionPending != 0 &&
               GOB_GetHotSpot(player, 3, 0, &hotspotX, &hotspotY)) {
        if (player->gob_work2 == 0) {
            int count = gPlayerTileContactType == 1 ? 3 : 1;
            if (count)
                do {
                    GXObject *projectile =
                        GOB_AddObject(gPlayerTileImpactObjectTypes[gPlayerTileContactType], player->gob_xpos + hotspotX,
                                      player->gob_ypos + hotspotY, gScriptCurrentGlob);
                    if (projectile != 0) {
                        SND_PlayObSound(player, gPlayerTileImpactSoundIds[gPlayerTileContactType], 0x80, 0x60);
                        player_init_tongue_projectile_motion(player, projectile);
                        if (gPlayerTileContactType == 1) {
                            gPlayerTileImpactAnimationIndex++;
                            if (gPlayerTileImpactAnimationIndex >= 3)
                                gPlayerTileImpactAnimationIndex = 0;
                            int oldAngle = projectile->gob_angle;
                            int newAngle = (oldAngle - gPlayerTileImpactBounceAngles[gPlayerTileImpactAnimationIndex]) &
                                           0x00ff0000;
                            projectile->gob_angle = newAngle;
                            int oldSin = S(oldAngle >> 16);
                            int newSin = S(newAngle >> 16);
                            int oldCos = C(oldAngle >> 16);
                            int newCos = C(newAngle >> 16);
                            int newY;
                            if (oldSin == 0)
                                newY = math_multiply_fixed_16_16(newSin, projectile->gob_xVel);
                            else if (oldSin == 0x10000)
                                newY = math_multiply_fixed_16_16(newSin, projectile->gob_yVel);
                            else if (oldSin == -0x10000)
                                newY = math_multiply_fixed_16_16(newSin, -projectile->gob_yVel);
                            else
                                newY = (math_multiply_fixed_16_16(newSin, projectile->gob_yVel) << 8) / (oldSin >> 8);
                            int newX;
                            if (oldCos == 0)
                                newX = math_multiply_fixed_16_16(newCos, projectile->gob_yVel);
                            else if (oldCos == 0x10000)
                                newX = math_multiply_fixed_16_16(newCos, projectile->gob_xVel);
                            else if (oldCos == -0x10000)
                                newX = math_multiply_fixed_16_16(newCos, -projectile->gob_xVel);
                            else
                                newX = (math_multiply_fixed_16_16(newCos, projectile->gob_xVel) << 8) / (oldCos >> 8);
                            if (oldSin == -0x10000)
                                newX = -newX;
                            if (oldCos == -0x10000)
                                newY = -newY;
                            projectile->gob_xVel = newX;
                            projectile->gob_yVel = newY;
                        }
                        if (gPlayerTileContactType == 3) {
                            gPlayerTileCollisionPending = 0;
                            gPlayerPendingContactHudIcon = -1;
                        }
                    }
                } while (--count);
        }
        ++player->gob_work2;
    }
    if (GOB_GetHotSpot(player, 3, 0, &hotspotX, &hotspotY) && player->gob_work2 == 0) {
        gPlayerVoicePlaybackDelay = 0x6c;
        ++player->gob_work2;
    }
}

// --- player_update_vertical_motion ---
extern "C" {
void player_apply_vertical_target_correction(GXObject *gob);
int collision_classify_player_wall_contact(GXObject *gob);
void player_update_vertical_motion(GXObject *player) {
    int slowdown;
    player->gob_yVel += player->gob_yAccl;
    if (player->gob_yVel < 0) {
        if (player->gob_yVel < -player->gob_maxyVel)
            player->gob_yVel = -player->gob_maxyVel;
    } else if (player->gob_yVel > player->gob_maxyVel)
        player->gob_yVel = player->gob_maxyVel;
    player_apply_vertical_target_correction(player);
    slowdown = collision_classify_player_wall_contact(player);
    if (slowdown) {
        if (player->gob_yVel > 0)
            player->gob_ypos += player->gob_yVel / slowdown;
        else
            player->gob_ypos += (player->gob_yVel >> 8) * ((0x18000 / slowdown) >> 8);
    } else
        player->gob_ypos += player->gob_yVel;
}
}
