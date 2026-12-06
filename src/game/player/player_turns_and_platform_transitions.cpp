#include "gex/game/collision_api.h"
#include "gex/game/object_api.h"
#include "gex/game/globals.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/player_api.h"
#include "gex/game/globals.h"
#include "gex/game/pair.h"
#include "gex/game/player.h"
#include "gex/game/object.h"
#include "gex/game/collision.h"

// --- player_run_turn ---
typedef unsigned int Word;
extern "C" {
void InitPlayerRunSkidding(GXObject *);
void InitPlayerRunSkidStop(GXObject *);

unsigned int player_set_stop_flag(void);
int player_set_stop_flag_tile_callback(GXObject *, unsigned char *);
int TILES_CheckOneXPoint(void *, GXObject *, int (*)(GXObject *, unsigned char *), int);
void InitPlayerRunTurnStop(GXObject *);
extern int abs(int);
}
extern "C" void PlayerRunTurn(GXObject *player) {
    Word direction = player->gob_flags & 0x80000000U;
    if ((direction == 0 && reinterpret_cast<unsigned char *>(&gInputControllers)[0x00] != 0) ||
        (direction != 0 && reinterpret_cast<unsigned char *>(&gInputControllers)[0x01] != 0)) {
        InitPlayerRunSkidding(player);
        return;
    }
    if ((direction != 0 && player->gob_xVel < 0) || (direction == 0 && player->gob_xVel > 0)) {
        InitPlayerRunSkidStop(player);
        return;
    }
    if (player_try_ground_action(reinterpret_cast<GXObject *>(player)) == 0) {
        player_update_horizontal_motion(reinterpret_cast<GXObject *>(player));
        player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(player));
        if (draw_character(gBlockAnims, reinterpret_cast<GXObject *>(player)) == 0) {
            player->gob_flags ^= 0x80000000U;
            InitPlayerFalling(reinterpret_cast<void **>(player));
            return;
        }
        gPlayerHorizontalStopDetected = 0;
        TILES_CheckOneXPoint(gBlockAnims, player, player_set_stop_flag_tile_callback, -0x180000);
        if (gPlayerHorizontalStopDetected != 0) {
            InitPlayerRunTurnStop(player);
            return;
        }
        EFECT_AddPuff(player->gob_xpos, player->gob_ypos, player->gob_flags & 0x80000000U, player->gob_angle,
                      player->gob_flags & 0xfU);
        int speed = player->gob_xVel;
        if (abs(speed) < 0x10000 || ((speed > 0) - (speed < 0)) != player->gob_work1) {
            InitPlayerRunTurnStop(player);
        }
    }
}

// --- player_sample_object_face_crawl_support ---
extern "C" {
void player_sample_object_face_crawl_support(GXObject *gob, GXObject *other) {
    AngleEdges edges;
    int x0;
    int x1;
    int y0;
    int y1;
    int x;
    int i;
    int j;

    if (CLD_ComputeAngleEdges(other, &edges)) {
        if ((gob->gob_angle + 0x200000) & 0x400000) {
            x0 = gob->gob_xpos - 0x180000;
            x1 = gob->gob_xpos + 0x180000;
            y0 = gob->gob_ypos - 0x100000;
            y1 = gob->gob_ypos + 0x100000;
        } else {
            x0 = gob->gob_xpos - 0x100000;
            x1 = gob->gob_xpos + 0x100000;
            y0 = gob->gob_ypos - 0x180000;
            y1 = gob->gob_ypos + 0x180000;
        }
        y0 = gPlayerStateTileOffsets[gob->gob_state] + y0 - 0x200000;
        y1 = gPlayerStateTileOffsets[gob->gob_state] + y1 - 0x200000;
        // Sample objects and tiles in the same perimeter order so either can support an edge.
        i = 0;
        x = x0;
        while (1) {
            if (x >= edges.left && x <= edges.right) {
                if (y0 >= edges.top && y0 <= edges.bottom)
                    gPlayerPlayerAirborneFaceCrawlTableSlot4[i] = 1;
                if (y1 >= edges.top && y1 <= edges.bottom)
                    gPlayerPlayerAirborneFaceCrawlTable[i] = 1;
            }
            if (x == x1)
                break;
            i++;
            x += 0x100000;
            if (x > x1)
                x = x1;
        }
        j = 0;
        while (1) {
            if (y0 >= edges.top && y0 <= edges.bottom) {
                if (x0 >= edges.left && x0 <= edges.right)
                    gPlayerPlayerAirborneFaceCrawlTableSlot2[j] = 1;
                if (x1 >= edges.left && x1 <= edges.right)
                    gPlayerPlayerAirborneFaceCrawlTableSlot3[j] = 1;
            }
            if (y0 == y1)
                break;
            j++;
            y0 += 0x100000;
            if (y0 > y1)
                y0 = y1;
        }
    }
}
}

// --- player_scale_tongue_projectile_velocity ---
// Reconstruction of player_scale_tongue_projectile_velocity (player_scale_tongue_projectile_velocity)
// Contract: /O2 /G5 /Oy /GR-, cdecl, one 4-byte pointer argument.
extern "C" {

extern int gPlayerPlatformTurnVelocityByContactType;

void player_scale_tongue_projectile_velocity(GXObject *tongue) {
    if (gPlayerPlayerMotionLevelUpdatesPointer != (void *)0x0) {
        tongue->gob_xVel = (int32_t)(((uint32_t)tongue->gob_xVel & 0xffffff00u) << 3);
        tongue->gob_yVel = (int32_t)(((uint32_t)tongue->gob_yVel & 0xffffff00u) << 3);
        return;
    }
    tongue->gob_xVel =
        ((int *)&gPlayerPlatformTurnVelocityByContactType)[gPlayerTileContactType] * (tongue->gob_xVel >> 8);
    tongue->gob_yVel =
        ((int *)&gPlayerPlatformTurnVelocityByContactType)[gPlayerTileContactType] * (tongue->gob_yVel >> 8);
}
}

// --- player_set_collision_edges_for_orientation ---
extern "C" unsigned char gPlayerPlatformTurnCollisionMaskByFacing;
extern "C" {
int player_set_collision_edges_for_orientation(GXObject *gex) {
    unsigned int collisionSides;
    collisionSides =
        ((unsigned int *)((char *)&gPlayerPlatformTurnCollisionMaskByFacing))[(gex->gob_flags & 0x80000000 ? 8 : 0) |
                                                                              gex->gob_angle >> 21];
    if (collisionSides & 0x1000)
        gex->gob_leftEdge = gex->gob_xpos;
    if (collisionSides & 0x100)
        gex->gob_rightEdge = gex->gob_xpos;
    if (collisionSides & 0x10)
        gex->gob_topEdge = gex->gob_ypos;
    if (collisionSides & 1)
        gex->gob_bottomEdge = gex->gob_ypos;
    return 1;
}
}

// --- player_set_collision_limit_pairs ---
extern "C" {

extern "C" void player_set_collision_limit_pairs(unsigned int collisionLimitFlags) {
    if ((collisionLimitFlags & 0x1000) != 0) {
        gCameraPlayerDeadZoneTop = 0xb40000;
        gCameraPlayerDeadZoneBottom = 0xbe0000;
        gCameraPlayerDeadZoneInitialTop = 0xb40000;
        gCameraPlayerDeadZoneInitialBottom = 0xbe0000;
    }
    if ((collisionLimitFlags & 0x100) != 0) {
        gCameraPlayerDeadZoneTop = 0xa00000;
        gCameraPlayerDeadZoneBottom = 0xb40000;
        gCameraPlayerDeadZoneInitialTop = 0xa00000;
        gCameraPlayerDeadZoneInitialBottom = 0xb40000;
    }
    if ((collisionLimitFlags & 0x10) != 0) {
        gCameraPlayerDeadZoneLeft = 0xa00000;
        gCameraPlayerDeadZoneRight = 0xaa0000;
        gCameraLeftwardTrackingLeftBoundary = 0xa00000;
        gCameraLeftwardTrackingRightBoundary = 0xaa0000;
        gCameraRightwardTrackingLeftBoundary = 0xa00000;
        gCameraRightwardTrackingRightBoundary = 0xaa0000;
    }
    if ((collisionLimitFlags & 1) != 0) {
        gCameraPlayerDeadZoneLeft = 0x960000;
        gCameraPlayerDeadZoneRight = 0xa00000;
        gCameraLeftwardTrackingLeftBoundary = 0x960000;
        gCameraLeftwardTrackingRightBoundary = 0xa00000;
        gCameraRightwardTrackingLeftBoundary = 0x960000;
        gCameraRightwardTrackingRightBoundary = 0xa00000;
    }
}
}

// --- player_set_x_accl ---
extern "C" {

extern "C" void PlayerSetXAccl(GXObject *player, int acceleration) {
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x01] != 0) {
        player->gob_xAccl = acceleration;
        return;
    }
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x00] != 0) {
        player->gob_xAccl = -acceleration;
    }
}
}

// --- player_shrink_to_tube ---

extern "C" void PlayerShrinkToTube(GXObject *player) {
    switch (player->gob_work0) {
    case 0:
        player->gob_xpos = gObject271ContactXPosition;
        player->gob_ypos = gPlayerOb271StateFlagSlot2;
        player->gob_xScale = 0xc000;
        player->gob_yScale = 0xc000;
        player->gob_work0++;
        break;

    case 1:
        InitPlayerGoThruTube(player);
        break;
    }
}

// --- player_side_inside45_trans ---

extern "C" {

extern unsigned int gPlayerPlatformTurnExitFacingByOrientation[];

extern int gPlayerPlatformTurnMotionOffsets[][5];
int player_set_collision_edges_for_orientation(GXObject *player);
void InitPlayerSideCrawl(GXObject *player);
void PlayerSideInside45Trans(GXObject *player) {
    unsigned int dir, flags;
    if (player_set_collision_edges_for_orientation(player)) {
        if ((player->gob_work0 += 0x8000) > 0x10000) {
            flags = player->gob_flags;
            dir = (flags & 0x80000000 ? 8 : 0) | player->gob_angle >> 21;
            player->gob_work0 -= 0x10000;
            player->gob_currentFrameIndex++;
            player->gob_xpos += gPlayerPlatformTurnMotionOffsets[gPlayerPlatformTurnXMotionRowByFacing[dir].a]
                                                                [player->gob_currentFrameIndex];
            player->gob_ypos += gPlayerPlatformTurnMotionOffsets[gPlayerPlatformTurnYMotionRowByFacing[dir].a]
                                                                [player->gob_currentFrameIndex];
            if (player->gob_currentFrameIndex > 3) {
                dir = gPlayerPlatformTurnExitFacingByOrientation[dir];
                flags &= 0x7fffffff;
                player->gob_flags = flags;
                player->gob_angle = (dir & 7) << 21;
                if (dir & 8) {
                    flags |= 0x80000000;
                    player->gob_flags = flags;
                }
                player->gob_xpos &= 0xffe00000;
                player->gob_xpos |= gPlayerPlatformTurnStartOffsetXByFacing[dir].dx;
                player->gob_ypos &= 0xffe00000;
                player->gob_ypos |= gPlayerPlatformTurnStartOffsetYByFacing[dir].dx;
                InitPlayerSideCrawl(player);
            }
        }
    }
}
}

// --- player_side_inside45_trans_backward ---
extern "C" {
extern "C" void PlayerSideInside45TransBackward() {}
}

// --- player_side_inside90_trans ---
extern "C" {

extern int gPlayerPlatformInsideCornerYMotionRowByFacing[];
extern int gPlayerPlatformInsideCornerExitFacingByOrientation[];
extern int gPlayerPlatformTurnExitTileOffsetXByFacing[];
extern int gPlayerPlatformTurnExitTileOffsetYByFacing[];

void player_follow_moving_platform(GXObject *);
int player_set_collision_edges_for_orientation(GXObject *);
void InitPlayerSideCrawl(GXObject *);
void PlayerSideInside90Trans(GXObject *gex) {
    player_follow_moving_platform(gex);
    if (!player_set_collision_edges_for_orientation(gex))
        return;
    int phase = gex->gob_work0 + 0x8000;
    gex->gob_work0 = phase;
    if (phase <= 0x10000)
        return;
    int flags = (int)gex->gob_flags;
    int angle = gex->gob_angle;
    int dir = ((unsigned int)(flags & 0x80000000) >> 28) | (angle >> 21);
    gex->gob_work0 = phase - 0x10000;
    int index = ++gex->gob_currentFrameIndex;
    int xstep = gPlayerPlatformInsideCornerMotionOffsets[gPlayerPlatformInsideCornerXMotionRowByFacing[dir].ix][index];
    int xpos = gex->gob_xpos;
    gex->gob_xpos = xpos + xstep;
    int ystep = gPlayerPlatformInsideCornerMotionOffsets[gPlayerPlatformInsideCornerXMotionRowByFacing[dir].iy][index];
    int ypos = gex->gob_ypos;
    gex->gob_ypos = ypos + ystep;
    if (index <= 3)
        return;
    int exitDir = gPlayerPlatformInsideCornerExitFacingByOrientation[dir];
    gex->gob_angle = (exitDir & 7) << 21;
    flags &= 0x7fffffff;
    gex->gob_flags = flags;
    if (exitDir & 8)
        gex->gob_flags = flags | 0x80000000;
    if (gex->gob_work4 != 0) {
        if (gex->gob_work4 == 2) {
            AngleEdges edges;
            if (platform_support_object != 0 && CLD_ComputeAngleEdges((GXObject *)platform_support_object, &edges))
                gex->gob_xpos = exitDir ? edges.left : edges.right;
        } else {
            gex->gob_xpos &= 0xffe00000;
            gex->gob_xpos |= gPlayerPlatformTurnExitTileOffsetXByFacing[exitDir * 2];
        }
    }
    if (gex->gob_work5 != 0) {
        if (gex->gob_work5 == 2) {
            AngleEdges edges;
            if (platform_support_object != 0 && CLD_ComputeAngleEdges((GXObject *)platform_support_object, &edges))
                gex->gob_ypos = edges.bottom;
        } else {
            gex->gob_ypos &= 0xffe00000;
            gex->gob_ypos |= gPlayerPlatformTurnExitTileOffsetYByFacing[exitDir * 2];
        }
    }
    InitPlayerSideCrawl(gex);
}
}

// --- player_side_inside90_trans_backward ---
extern "C" {
extern "C" void PlayerSideInside90TransBackward() {}
}

// --- player_side_jump ---
extern "C" {
void InitPlayerStopFall(GXObject *);

int player_record_airborne_motion_and_clear_speed(GXObject *, unsigned char *);
int TILES_CheckYTileClid(void *, GXObject *, int (*)(GXObject *, unsigned char *));

void PlayerSideJump(GXObject *gob) {
    gob->gob_xVel = gob->gob_work4;
    gob->gob_yVel = gob->gob_work5;
    gob->gob_angle += gob->gob_work1;
    gob->gob_angle &= 0xff0000;
    gob->gob_work0 += 0xc000;
    if (gob->gob_work0 >= 0x10000) {
        gob->gob_work0 -= 0x10000;
        gob->gob_currentFrameIndex++;
        if (gob->gob_currentFrameIndex > 2) {
            if (gob->gob_angle == 0xc00000)
                gob->gob_angle = 0;
            gob->gob_ypos += 0x100000;
            gPlayerSideJumpVelocity = 0xfffe0000;
            gob->gob_oldContourDist = 0xfffe0000;
            InitPlayerFalling(reinterpret_cast<void **>(gob));
            return;
        }
        GOB_KeepOutOfTiles(reinterpret_cast<GXObject *>(gob));
    }
    if (gob->gob_work2) {
        if (gob->gob_work3) {
            player_update_vertical_motion(gob);
            TILES_CheckYTileClid(gBlockAnims, gob, player_record_airborne_motion_and_clear_speed);
            player_update_horizontal_motion(reinterpret_cast<GXObject *>(gob));
            player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(gob));
        } else {
            player_update_horizontal_motion(reinterpret_cast<GXObject *>(gob));
            player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(gob));
            player_update_vertical_motion(gob);
            TILES_CheckYTileClid(gBlockAnims, gob, player_record_airborne_motion_and_clear_speed);
        }
        if (player_apply_pending_vertical_impulse(gob)) {
            gob->gob_ypos += 0x100000;
            return;
        }
        if (player_try_land_on_contour(gob, 0x200000)) {
            gob->gob_ypos += 0x100000;
            gPlayerSideJumpVelocity = 0xfffe0000;
            gob->gob_oldContourDist = 0xfffe0000;
            InitPlayerStopFall(gob);
            return;
        }
    }
    gob->gob_work2++;
}
}

// --- player_side_outside45_trans_backward ---
extern "C" {
extern "C" void PlayerSideOutside45TransBackward() {}
}
