#include "gex/game/collision_api.h"
#include "gex/game/globals.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"
#include "gex/game/globals.h"
#include "gex/game/corner_offset.h"
#include "gex/game/gob.h"
#include "gex/game/player.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/game/collision.h"
#include "gex/engine/spatial_sound.h"
#include "gex/game/level_state.h"

// --- player_init_inside_corner_turn_from_floor ---

extern "C" {

void PlayerSideInside90Trans(GXObject *gex);
void player_init_inside_corner_turn_from_floor(GXObject *gex) {
    int direction;
    unsigned int savedXPosition;
    GOB_ResetState(reinterpret_cast<GXObject *>(gex));
    direction = (gex->gob_flags & 0x80000000 ? 8 : 0) | gex->gob_angle >> 21;
    gex->gob_work0 = 0;
    gex->gob_state = 0x42;
    gex->gob_currentFrameGroup = 0x51;
    gex->gob_xpos &= 0xffe00000;
    gex->gob_currentFrameIndex = 0;
    gex->gob_xpos |= kPlayerCornerOffsetsByFacing[direction].dx;
    gex->gob_ypos += 0x200000;
    savedXPosition = gex->gob_xpos;
    gex->gob_xpos += direction != 4 ? 0x10000 : -0x10000;
    draw_character(gBlockAnims, reinterpret_cast<GXObject *>(gex));
    gex->gob_xpos = savedXPosition;
    gex->gob_ypos -= 0x180000;
    gex->gob_xpos +=
        gPlayerPlatformInsideCornerMotionOffsets[gPlayerPlatformInsideCornerXMotionRowByFacing[direction].ix]
                                                [gex->gob_currentFrameIndex];
    gex->gob_ypos +=
        gPlayerPlatformInsideCornerMotionOffsets[gPlayerPlatformInsideCornerXMotionRowByFacing[direction].iy]
                                                [gex->gob_currentFrameIndex];
    gex->gob_work4 = 0;
    gex->gob_work5 = 0;
    PlayerSideInside90Trans(gex);
}
}

// --- player_init_inside_corner_turn_on_platform ---
extern "C" {
void player_init_inside_corner_turn(GXObject *gex, int adjustX, int adjustY);
void player_init_inside_corner_turn_on_platform(GXObject *gex, int adjustX, int adjustY) {
    AngleEdges edges;
    int direction;
    GOB_ResetState(reinterpret_cast<GXObject *>(gex));
    if (platform_support_object && CLD_ComputeAngleEdges(static_cast<GXObject *>(platform_support_object), &edges)) {
        direction = (gex->gob_flags & 0x80000000 ? 8 : 0) | gex->gob_angle >> 21;
        if (adjustX) {
            if (direction != 0xe)
                gex->gob_xpos = edges.left - 0x180000;
            else
                gex->gob_xpos = edges.right + 0x180000;
        }
        if (adjustY)
            gex->gob_ypos = edges.bottom + 0x180000;
        player_init_inside_corner_turn(gex, adjustX ? 2 : 0, adjustY ? 2 : 0);
    }
}
}

// --- player_init_level_entry_state ---
extern "C" {

extern int gLevelCameraTransitionDeltaY;
extern int gPlayerLevelTransitionProgress;

extern char gPlayerTransitionModeErrorFormat[];

void player_update_level_entry_transition(GXObject *gex);
void GFX_Fade(int steps, int r0, int r1, int g0, int g1, int b0, int b1);
void InitPlayerStartFromCamera(GXObject *gex);
}
extern "C" void player_init_level_entry_state(GXObject *gex) {
    GOB_ResetState(reinterpret_cast<GXObject *>(gex));
    switch (gPlayerLevelEntryMode) {
    case 0:
        gPlayerInitializationComplete = 0;
        gex->gob_state = 1;
        gex->gob_currentFrameIndex = 0;
        gex->gob_work1 = 0;
        gex->gob_currentFrameGroup = 0x30;
        gex->gob_work0 = 0xd;
        gPlayerLevelTransitionOffsetX = 0;
        gPlayerLevelTransitionOffsetY = 0;
        gex->gob_work4 = 0;
        gex->gob_work5 = gPlayerLevelTransitionOffsetY / -13;
        gObject307FadeSuppressed = 1;
        gLevelCameraTransitionDeltaX = gCameraTargetXPosition - gCameraXPosition;
        gLevelCameraTransitionDeltaY = gCameraTargetYPosition - gCameraYPosition;
        gPlayerLevelTransitionProgress = 0;
        gLevelOb229StateFlag = 1;
        SND_PlayObSound(gex, 0x89, 0x80, 0x60);
        player_update_level_entry_transition(gex);
        GFX_Fade(7, 0, 0xff, 0, 0xff, 0, 0xff);
        break;
    case 1:
        gPlayerInitializationComplete = 0;
        InitPlayerStartFromCamera(gex);
        break;
    default:
        TracePrintf_Debug(gPlayerTransitionModeErrorFormat, gPlayerLevelEntryMode);
        break;
    }
    gPlayerLevelEntryMode = -1;
}

// --- player_init_level_exit_transition ---
extern "C" {

extern int gLevelCameraTransitionDeltaY;
extern int gPlayerLevelTransitionProgress;

void GFX_Fade(int, int, int, int, int, int, int);

void player_update_level_exit_transition(GXObject *);
}

extern "C" void player_init_level_exit_transition(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_work1 = player->gob_state;
    player->gob_currentFrameIndex = 0;
    player->gob_work0 = 0;
    player->gob_work2 = 0;
    player->gob_work4 = 0;
    player->gob_state = 2;
    player->gob_currentFrameGroup = 0x30;
    player->gob_work5 = 0;

    gLevelCameraTransitionDeltaX = gCameraStartXPosition - gCameraXPosition;
    gPlayerLevelTransitionOffsetX = 0;
    gLevelCameraTransitionDeltaY = gCameraStartYPosition - gCameraYPosition;
    gPlayerLevelTransitionOffsetY = 0;
    gPlayerLevelTransitionProgress = 0;
    gObject307FadeSuppressed = 1;

    if (gLevelEntryMetadataTable[gLevelSelectedDestinationIndex].info & 0x80) {
        GFX_Fade(10, 0, 0, 0, 0, 0, 0);
    } else if (gPlayerPendingLevelExitType != 4) {
        GFX_Fade(10, 0x7f, 0x7f, 0x7b, 0x7b, 0xff, 0xff);
    } else {
        GFX_Fade(10, 0, 0, 0, 0, 0, 0);
    }

    SND_PlayObSound(player, 0x8a, 0x80, 0x60);
    player_update_level_exit_transition(player);
}

// --- player_init_tongue_projectile_motion ---
typedef struct TongueVel {
    int xVel;
    int yVel;
} TongueVel;
typedef struct TongueAim {
    int xVel;
    int yVel;
    int angle;
} TongueAim;
extern "C" {
extern TongueVel gPlayerTongueVelocityByAngle[];
extern TongueAim gPlayerTongueAimByOrientation[];
extern TongueAim gPlayerTongueAimByFacing[];

void player_scale_tongue_projectile_velocity(GXObject *tongue);
void player_init_tongue_projectile_motion(GXObject *gex, GXObject *tongue) {
    int orientationIndex;
    int angle;
    GOB_SetObjectDisplayPriority(tongue, gex->gob_flags & 0xf);
    GOB_PutObjectBehindObject(tongue, gex);
    tongue->gob_maxxVel = 0x7fffffff;
    tongue->gob_maxyVel = 0x7fffffff;
    switch (gex->gob_state) {
    default:
        tongue->gob_angle = gex->gob_flags & 0x80000000 ? 0x800000 : 0;
        tongue->gob_xVel = gex->gob_flags & 0x80000000 ? 0x10000 : -0x10000;
        tongue->gob_yVel = 0;
        player_scale_tongue_projectile_velocity(tongue);
        tongue->gob_xVel += gex->gob_xVel;
        if (gPlayerPlayerMotionLevelUpdatesPointer == tongue)
            tongue->gob_yAccl = 0x14000;
        return;
    case 0x14:
    case 0x27:
        tongue->gob_angle = 0x400000;
        tongue->gob_xVel = 0;
        tongue->gob_yVel = -0x10000;
        player_scale_tongue_projectile_velocity(tongue);
        return;
    case 0x2f:
        angle = gex->gob_angle;
        tongue->gob_angle = (angle + 0x400000) & 0xff0000;
        tongue->gob_xVel = gPlayerTongueVelocityByAngle[angle >> 22].xVel;
        tongue->gob_yVel = gPlayerTongueVelocityByAngle[angle >> 22].yVel;
        player_scale_tongue_projectile_velocity(tongue);
        return;
    case 0x3a:
        orientationIndex = (gex->gob_flags & 0x80000000 ? 8 : 0) | gex->gob_angle >> 21;
        tongue->gob_xVel = gPlayerTongueAimByOrientation[orientationIndex].xVel;
        tongue->gob_yVel = gPlayerTongueAimByOrientation[orientationIndex].yVel;
        tongue->gob_angle = gPlayerTongueAimByOrientation[orientationIndex].angle;
        player_scale_tongue_projectile_velocity(tongue);
        return;
    case 0x3b:
        orientationIndex = (gex->gob_flags & 0x80000000 ? 8 : 0) | gex->gob_angle >> 21;
        tongue->gob_xVel = gPlayerTongueAimByFacing[orientationIndex].xVel;
        tongue->gob_yVel = gPlayerTongueAimByFacing[orientationIndex].yVel;
        tongue->gob_angle = gPlayerTongueAimByFacing[orientationIndex].angle;
        player_scale_tongue_projectile_velocity(tongue);
        return;
    }
}
}

// --- player_jump_swallow ---
extern "C" {

unsigned int player_update_boundary_contact_and_get_previous(GXObject *);
void player_commit_pending_swallow(void);

void InitPlayerJumpTailWhack(GXObject *);

int player_try_air_tail_whack(GXObject *);
int player_try_bounce_fall(GXObject *);

int player_record_airborne_motion_and_clear_speed(GXObject *, unsigned char *);
int TILES_CheckYTileClid(void *, GXObject *, int (*)(GXObject *, unsigned char *));

void InitPlayerStopFall(GXObject *);
void PlayerJumpSwallow(GXObject *player) {
    int bounceClear;
    if ((reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] != 0 ||
         (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0 &&
          player_update_boundary_contact_and_get_previous(player) != 0)) &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] == 0) {
        player_commit_pending_swallow();
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) {
            InitPlayerFall(reinterpret_cast<GXObject *>(player));
            return;
        }
        InitPlayerJumpTailWhack(player);
        return;
    }
    player_state_unknown(player);
    if (player_try_air_to_face_crawl(reinterpret_cast<GXObject *>(player)) == 0 &&
        player_try_air_tail_whack(player) == 0 && (bounceClear = !player_try_bounce_fall(player))) {
        ++player->gob_work0;
        if (player->gob_work0 >= 4) {
            player->gob_work0 = 0;
            if (player->gob_currentFrameIndex == 0) {
                player_commit_pending_swallow();
                InitPlayerFall(reinterpret_cast<GXObject *>(player));
                return;
            }
            ++player->gob_currentFrameIndex;
            GOB_KeepOutOfTiles(reinterpret_cast<GXObject *>(player));
        }
        player_apply_horizontal_input_in_air(player, 0x10000);
        player_update_horizontal_motion(reinterpret_cast<GXObject *>(player));
        gPlayerTileCollisionContactCount = 0;
        player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(player));
        player_update_vertical_motion(player);
        TILES_CheckYTileClid(gBlockAnims, player, player_record_airborne_motion_and_clear_speed);
        player_spawn_splash_on_boundary_crossing(player);
        if (player_apply_pending_vertical_impulse(player) != 0) {
            player_commit_pending_swallow();
            return;
        }
        if (player_try_land_on_contour(player, 0) != 0) {
            player_commit_pending_swallow();
            InitPlayerStopFall(player);
        }
    }
}
}

// --- player_kill ---

extern "C" void PlayerKill(void) {
    if (gPlayerObject && gPlayerHitPointCount) {
        gPlayerCollisionType = 0x14;
        if (!gCameraHorizontalScrollOffset) {
            gCameraHorizontalScrollOffset++;
            gGameWorldFreezeCount++;
        }
        gPlayerObject->gob_flashTime = 0x5a;
        gPlayerPlayerFaceActionsDamageStateFlagSlot4 = 0;
        if (gObject259CameraScrollOffset) {
            reinterpret_cast<unsigned char *>(&gInputControllers)[0x01] = 0;
            reinterpret_cast<unsigned char *>(&gInputControllers)[0x00] = 0;
        }
        if (!gCurrentLevelIsBonus) {
            if (!player_play_voice_clip_if_enabled(0x55))
                gPlayerVoicePlaybackDelay = 0x76;
            gPlayerHitPointCount = 0;
            player_reset_powerups(reinterpret_cast<GXObject *>(gPlayerObject));
            gEatenObjectQueue[0] = -1;
            gEatenObjectQueue[1] = -1;
            gEatenObjectQueue[2] = -1;
            gPlayerPendingContactHudIcon = -1;
            gPlayerPendingPickupType = -1;
            CollectibleReset();
            if (!gLevelSelectReturnRequested && !gPlayerDeathTransitionPending)
                gPlayerExtraLifeCount--;
        } else
            gPlayerBonusLevelDamageOccurred = 1;
    }
}

// --- player_launch ---
extern "C" {

extern "C" void PlayerLaunch(GXObject *player) {
    if (player_initialization_state != 0) {
        if (draw_character(gBlockAnims, reinterpret_cast<GXObject *>(player)) != 0)
            return;
    }
    gPlayerPlayerFaceActionsDamageStateFlagSlot3 = 0;
    player->gob_state = 0xc;
    player->gob_currentFrameIndex = 2;
    PlayerStandJump(reinterpret_cast<GXObject *>(player));
}
}

// --- player_load_state_collision_parameters ---
extern "C" {

extern int gPlayerCollisionLeftExtentByState[];
extern int gPlayerCollisionRightExtentByState[];
extern int gPlayerCameraOffsetXByState[];

extern int gLevelPlayerCollisionFlags[];

extern int gPlayerCameraLimitTransitionTimer;
extern volatile int gPlayerCameraLimitCachedOrientation;
extern int gPlayerPlayerTransitionsLifecycleStateFlag;
extern int gLevelStreamTransitionActive;
void player_set_collision_limit_pairs(int value);
void player_load_state_collision_parameters(GXObject *gob) {
    unsigned int index;
    gLevelCameraHorizontalFollowSpeed =
        gPlayerCollisionLeftExtentByState[gob->gob_state] +
        (gPlayerCollisionTileResolutionLethalContactsState && (*(kPlayerMotionStateFlags + gob->gob_state) & 1)
             ? gPlayerCollisionRightExtentByState[gob->gob_state]
             : 0);
    gLevelCameraVerticalFollowSpeed =
        gPlayerCollisionRightExtentByState[gob->gob_state] +
        (gPlayerCollisionTileResolutionLethalContactsState && (kPlayerMotionStateFlags[gob->gob_state] & 1)
             ? gPlayerCollisionLeftExtentByState[gob->gob_state]
             : 0);
    gCameraScreenOffsetX = gPlayerCameraOffsetXByState[gob->gob_state];
    gCameraScreenOffsetY = gPlayerStateTileOffsets[gob->gob_state];
    gPlayerCurrentTransitionState = gob->gob_state;
    gPlayerPreviousCollisionResponse = gob->gob_f110;
    gPlayerMotionCategory = kPlayerMotionStateFlags[gob->gob_state] >> 28;
    switch (gPlayerMotionCategory) {
    case 0:
        if (gPlayerCurrentTransitionState == 9)
            gCameraVerticalFollowTransitionState = 0;
        else if (!gCameraVerticalFollowTransitionState)
            gCameraVerticalFollowTransitionState = 1;
        gPlayerCameraLimitTransitionTimer = 0;
        gPlayerCameraLimitCachedOrientation = -1;
        gCameraLeftwardTrackingLeftBoundary = 0xe00000;
        gCameraLeftwardTrackingRightBoundary = 0xe80000;
        gCameraRightwardTrackingLeftBoundary = 0x580000;
        gCameraRightwardTrackingRightBoundary = 0x600000;
        if (gCameraVerticalFollowTransitionState == 1) {
            gCameraPlayerDeadZoneInitialTop = 0xb40000;
            gCameraPlayerDeadZoneInitialBottom = 0xb40000;
        } else {
            gCameraPlayerDeadZoneInitialTop = 0x780000;
            gCameraPlayerDeadZoneInitialBottom = 0xb40000;
        }
        gCameraPlayerDeadZoneTop = gCameraPlayerDeadZoneInitialTop;
        gCameraPlayerDeadZoneBottom = gCameraPlayerDeadZoneInitialBottom;
        gPlayerPlayerTransitionsLifecycleStateFlag = gCameraPlayerDeadZoneBottom;
        break;
    case 1:
        gPlayerCameraLimitTransitionTimer = 0;
        gPlayerCameraLimitCachedOrientation = -1;
        gCameraLeftwardTrackingLeftBoundary = 0xe00000;
        gCameraLeftwardTrackingRightBoundary = 0xe80000;
        gCameraRightwardTrackingLeftBoundary = 0x580000;
        gCameraRightwardTrackingRightBoundary = 0x600000;
        gCameraPlayerDeadZoneInitialTop = 0x780000;
        gCameraPlayerDeadZoneInitialBottom = 0xb40000;
        gCameraPlayerDeadZoneTop = 0x780000;
        gCameraPlayerDeadZoneBottom = 0xb40000;
        gPlayerPlayerTransitionsLifecycleStateFlag = 0xb40000;
        break;
    case 2:
        gCameraVerticalFollowTransitionState = 0;
        index = (gob->gob_flags & 0x80000000 ? 8 : 0) | gob->gob_angle >> 21;
        gPlayerCameraLimitTransitionTimer--;
        if (index != static_cast<unsigned int>(gPlayerCameraLimitCachedOrientation)) {
            if (gPlayerCameraLimitTransitionTimer <= 0)
                gPlayerCameraLimitCachedOrientation = index;
            else
                index = gPlayerCameraLimitCachedOrientation;
        } else
            gPlayerCameraLimitTransitionTimer = 0;
        player_set_collision_limit_pairs(gLevelPlayerCollisionFlags[index]);
        gPlayerPlayerTransitionsLifecycleStateFlag = 0;
        break;
    case 3:
        gCameraVerticalFollowTransitionState = 0;
        gPlayerCameraLimitTransitionTimer = 0;
        gCameraLeftwardTrackingLeftBoundary = 0x960000;
        gCameraLeftwardTrackingRightBoundary = 0xaa0000;
        gCameraRightwardTrackingLeftBoundary = 0x960000;
        gCameraRightwardTrackingRightBoundary = 0xaa0000;
        gCameraPlayerDeadZoneInitialTop = 0x960000;
        gCameraPlayerDeadZoneInitialBottom = 0xaa0000;
        gCameraPlayerDeadZoneLeft = 0x960000;
        gCameraPlayerDeadZoneRight = 0xaa0000;
        gCameraPlayerDeadZoneTop = 0x960000;
        gCameraPlayerDeadZoneBottom = 0xaa0000;
        gPlayerCameraLimitCachedOrientation = -1;
        gPlayerPlayerTransitionsLifecycleStateFlag = 0;
        break;
    case 4:
        gCameraVerticalFollowTransitionState = 0;
        gPlayerCameraLimitTransitionTimer = 0;
        gPlayerCameraLimitCachedOrientation = -1;
        gCameraLeftwardTrackingLeftBoundary = 0xe00000;
        gCameraLeftwardTrackingRightBoundary = 0xe80000;
        gCameraRightwardTrackingLeftBoundary = 0x580000;
        gCameraRightwardTrackingRightBoundary = 0x600000;
        gCameraPlayerDeadZoneInitialTop = 0x780000;
        gCameraPlayerDeadZoneInitialBottom = 0xb40000;
        gCameraPlayerDeadZoneTop = 0x780000;
        gCameraPlayerDeadZoneBottom = 0xb40000;
        gPlayerPlayerTransitionsLifecycleStateFlag = 0xb40000;
        break;
    case 5:
        gCameraVerticalFollowTransitionState = 0;
        gPlayerPlayerTransitionsLifecycleStateFlag = 0;
        break;
    }
    if (gLevelStreamTransitionActive) {
        gCameraPreviousLeftwardDeadZoneLeft = gCameraLeftwardTrackingLeftBoundary;
        gCameraPreviousLeftwardDeadZoneRight = gCameraLeftwardTrackingRightBoundary;
        gCameraPreviousRightwardDeadZoneLeft = gCameraRightwardTrackingLeftBoundary;
        gCameraPreviousRightwardDeadZoneRight = gCameraRightwardTrackingRightBoundary;
        gLevelCameraPreviousUpperDeadZone = gCameraPlayerDeadZoneInitialTop;
        gLevelCameraPreviousLowerDeadZone = gCameraPlayerDeadZoneInitialBottom;
        gLevelCameraAlternateUpperDeadZone = gCameraPlayerDeadZoneInitialTop;
        gLevelCameraAlternateLowerDeadZone = gCameraPlayerDeadZoneInitialBottom;
    }
}
}

// --- player_nudge_sideways_near_fall_contour ---
extern "C" {

extern "C" void player_nudge_sideways_near_fall_contour(GXObject *playerObject) {
    int leftContourDistance;
    int rightContourDistance;

    if (gPlayerAirVelocity != 0 && playerObject->gob_xVel == 0 && playerObject->gob_xAccl == 0) {
        leftContourDistance =
            collision_get_vertical_contour_distance(reinterpret_cast<const gex::LevelState *>(gBlockAnims),
                                                    playerObject->gob_xpos - 0xc0000, playerObject->gob_ypos);
        rightContourDistance =
            collision_get_vertical_contour_distance(reinterpret_cast<const gex::LevelState *>(gBlockAnims),
                                                    playerObject->gob_xpos + 0xc0000, playerObject->gob_ypos);
        if (leftContourDistance < 0x100000 && leftContourDistance > -0x100000) {
            playerObject->gob_xVel = static_cast<int32_t>(0xfffe0000);
            return;
        }
        if (rightContourDistance < 0x100000 && rightContourDistance > -0x100000) {
            playerObject->gob_xVel = static_cast<int32_t>(0x20000);
        }
    }
}
}

// --- player_plat_air_to_side_crawl ---
extern "C" {
extern "C" void player_follow_moving_platform(GXObject *);

extern "C" void PlayerPlatAirToSideCrawl(GXObject *player) {
    player_follow_moving_platform(player);
    int workCounter = player->gob_work0 + 1;
    player->gob_work0 = workCounter;
    if (workCounter >= 1) {
        int frameState = player->gob_currentFrameIndex;
        if (frameState == 4) {
            InitPlayerPlatSideCrawl(player);
            return;
        }
        player->gob_work0 = 0;
        player->gob_currentFrameIndex = frameState + 1;
    }
}
}

// --- player_plat_side_getup ---
extern "C" {
extern "C" void PlayerPlatSideGetup() {}
}

// --- player_plat_side_outside90_trans ---
extern "C" {
extern "C" void PlayerPlatSideOutside90Trans() {}
}
