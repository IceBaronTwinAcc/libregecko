#include "gex/engine/level_api.h"
#include "gex/engine/debug.h"
#include "gex/game/collision_api.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/player_api.h"
#include "gex/game/globals.h"
#include "gex/engine/unaligned.h"
#include "gex/game/player.h"
#include "gex/game/object.h"
#include "gex/game/collision.h"

// --- player_side_outside90_trans_backward ---
extern "C" {
extern "C" void PlayerSideOutside90TransBackward() {}
}

// --- player_side_slap ---
extern "C" {
void InitPlayerSideJump(GXObject *);
void InitPlayerSideTongueLash(GXObject *);
int player_check_and_adjust_side_crawl_support(GXObject *);
int player_set_collision_edges_for_orientation(GXObject *);
void player_follow_moving_platform(GXObject *);
void InitPlayerSideCrawl(GXObject *);
void PlayerSideSlap(GXObject *player) {
    int angle;
    int step;
    if (gPlayerButtonUnk10 == 0 && reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] == 0 &&
        player_check_and_adjust_side_crawl_support(player) != 0) {
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] != 0 &&
            reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] == 0) {
            InitPlayerSideTongueLash(player);
            return;
        }
        gPlayerPlayerSideCrawlAttacksStateFlag = 1;
        if (player_set_collision_edges_for_orientation(player) == 0)
            return;
        player_follow_moving_platform(player);
        angle = player->gob_work0 + 0x8000;
        player->gob_work0 = angle;
        if (angle < 0x10000)
            return;
        angle -= 0x10000;
        step = player->gob_work1;
        player->gob_work0 = angle;
        if (step != 0 && player->gob_currentFrameIndex == 0)
            player->gob_currentFrameIndex = 3;
        else
            player->gob_currentFrameIndex++;
        if (player->gob_currentFrameIndex > 4)
            InitPlayerSideCrawl(player);
        else
            PlayerBreakSomething(player);
        return;
    }
    InitPlayerSideJump(player);
}
}

// --- player_side_spin ---
extern "C" {
void InitPlayerSideJump(GXObject *);
void InitPlayerSideTongueLash(GXObject *);
int player_set_collision_edges_for_orientation(GXObject *);
int player_check_and_adjust_side_crawl_support(GXObject *);
void player_follow_moving_platform(GXObject *);
void InitPlayerSideSpinAround(GXObject *);
void PlayerSideSpin(GXObject *player) {
    if (gPlayerButtonUnk10 == 0 && reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] == 0 &&
        player_check_and_adjust_side_crawl_support(player) != 0) {
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] != 0 &&
            reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] == 0) {
            InitPlayerSideTongueLash(player);
            return;
        }
        gPlayerPlayerSideCrawlAttacksStateFlag = 1;
        if (player_set_collision_edges_for_orientation(player) == 0)
            return;
        player_follow_moving_platform(player);
        int angle = player->gob_work0 + 0x8000;
        player->gob_work0 = angle;
        if (angle < 0x10000)
            return;
        player->gob_work0 = angle - 0x10000;
        int step = player->gob_currentFrameIndex + 1;
        player->gob_currentFrameIndex = step;
        if (step > 2) {
            InitPlayerSideSpinAround(player);
            return;
        }
        PlayerBreakSomething(player);
        return;
    }
    InitPlayerSideJump(player);
}
}

// --- player_side_spin_around ---
extern "C" {
int player_check_and_adjust_side_crawl_support(GXObject *);
int player_set_collision_edges_for_orientation(GXObject *);
void player_follow_moving_platform(GXObject *);
void InitPlayerSideJump(GXObject *);
void InitPlayerSideTongueLash(GXObject *);
void InitPlayerSideUnspin(GXObject *);
void PlayerSideSpinAround(GXObject *player) {
    if (gPlayerButtonUnk10 != 0 || reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0 ||
        player_check_and_adjust_side_crawl_support(player) == 0) {
        InitPlayerSideJump(player);
        return;
    }
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] != 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] == 0) {
        InitPlayerSideTongueLash(player);
        return;
    }
    gPlayerPlayerSideCrawlAttacksStateFlag = 1;
    if (player_set_collision_edges_for_orientation(player) == 0)
        return;
    player_follow_moving_platform(player);
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x06] == 0)
        player->gob_work3 = 1;
    player->gob_work0 += 0x10000;
    if (player->gob_work0 < 0x10000)
        return;
    player->gob_work0 -= 0x10000;
    ++player->gob_currentFrameIndex;
    if (player->gob_currentFrameIndex > 8) {
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x06] == 0 || player->gob_work3 == 0) {
            InitPlayerSideUnspin(player);
            return;
        }
        player->gob_currentFrameIndex = 3;
        player->gob_work3 = 0;
        gPlayerVoicePlaybackDelay = 0x67;
    }
    PlayerBreakSomething(player);
}
}

// --- player_side_swallow ---
extern "C" {

void player_commit_pending_swallow(void);
void InitPlayerSideJump(GXObject *);
void InitPlayerSideSpin(GXObject *);
int player_set_collision_edges_for_orientation(GXObject *);
void player_follow_moving_platform(GXObject *);
void InitPlayerSideCrawl(GXObject *);

void PlayerSideSwallow(GXObject *player) {
    if ((reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] != 0 ||
         reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] == 0) {
        player_commit_pending_swallow();
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) {
            InitPlayerSideJump(player);
            return;
        }
        InitPlayerSideSpin(player);
        return;
    }
    if (player_set_collision_edges_for_orientation(player) != 0) {
        player_follow_moving_platform(player);
        player->gob_work0++;
        if (player->gob_work0 >= 3) {
            player->gob_work0 = 0;
            player->gob_currentFrameIndex++;
            if (player->gob_currentFrameIndex > 3) {
                player_commit_pending_swallow();
                InitPlayerSideCrawl(player);
            }
        }
    }
}
}

// --- player_side_tail_whap ---
extern "C" {
int player_check_and_adjust_side_crawl_support(GXObject *);
int player_set_collision_edges_for_orientation(GXObject *);
void player_follow_moving_platform(GXObject *);
void InitPlayerSideJump(GXObject *);
void InitPlayerSideTongueLash(GXObject *);
void InitPlayerSideCrawl(GXObject *);

void PlayerSideTailWhap(GXObject *player) {
    if (gPlayerButtonUnk10 == 0 && reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] == 0 &&
        player_check_and_adjust_side_crawl_support(player) != 0) {
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] != 0 &&
            reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] == 0) {
            InitPlayerSideTongueLash(player);
            return;
        }
        gPlayerPlayerSideCrawlAttacksStateFlag = 1;
        if (player_set_collision_edges_for_orientation(player) == 0) {
            return;
        }
        player_follow_moving_platform(player);
        int angle = player->gob_work0 + 0x8000;
        player->gob_work0 = angle;
        if (angle >= 0x10000) {
            player->gob_work0 = angle - 0x10000;
            int frame = player->gob_currentFrameIndex + 1;
            player->gob_currentFrameIndex = frame;
            if (frame > 4) {
                InitPlayerSideCrawl(player);
            } else {
                PlayerBreakSomething(player);
            }
        }
        return;
    }
    InitPlayerSideJump(player);
}
}

// --- player_side_tongue_lash ---
extern "C" {

int player_set_collision_edges_for_orientation(GXObject *);
void player_follow_moving_platform(GXObject *);
void player_state_tongue_lash(GXObject *);
void player_clear_tongue_lash_flag(void);
void InitPlayerSideSwallow(GXObject *);
void InitPlayerSideCrawl(GXObject *);
void InitPlayerSideJump(GXObject *);
void InitPlayerSideSpin(GXObject *);

void PlayerSideTongueLash(GXObject *gex) {
    if ((reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] != 0 ||
         reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] == 0) {
        player_clear_tongue_lash_flag();
        if (current_rider_object != 0) {
            InitPlayerSideSwallow(gex);
            return;
        }
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) {
            InitPlayerSideJump(gex);
            return;
        }
        InitPlayerSideSpin(gex);
        return;
    }
    if (player_set_collision_edges_for_orientation(gex) != 0) {
        player_follow_moving_platform(gex);
        int frameProgress = gex->gob_work0 + 0x10000;
        gex->gob_work0 = frameProgress;
        if (frameProgress >= 0x10000) {
            gex->gob_work0 = frameProgress - 0x10000;
            ++gex->gob_currentFrameIndex;
            if (gex->gob_currentFrameIndex > 12) {
                player_clear_tongue_lash_flag();
                if (current_rider_object != 0) {
                    InitPlayerSideSwallow(gex);
                    return;
                }
                InitPlayerSideCrawl(gex);
                return;
            }
            player_state_tongue_lash(gex);
        }
        player_position_caught_object_at_mouth(gex);
    }
}
}

// --- player_side_u_turn ---
extern "C" {

extern unsigned int gPlayerSideCrawlFacingByOrientation[16];
int player_set_collision_edges_for_orientation(GXObject *gex);
void player_follow_moving_platform(GXObject *gex);
void InitPlayerSideCrawl(GXObject *gex);
void InitPlayerSideJump(GXObject *gex);
void PlayerSideUTurn(GXObject *gex) {
    unsigned int flags;
    unsigned int dir;
    int step;
    if (!gPlayerButtonUnk10 && !reinterpret_cast<unsigned char *>(&gInputControllers)[0x14]) {
        if (player_set_collision_edges_for_orientation(gex)) {
            player_follow_moving_platform(gex);
            if ((gex->gob_work0 += 0x10000) > 0x10000) {
                gex->gob_work0 -= 0x10000;
                gex->gob_currentFrameIndex++;
                if (gex->gob_work1 & 0x10) {
                    step = (gex->gob_work1 & 0xf) << 3;
                    gex->gob_xpos +=
                        -(gex::byte_offset_ref<int>((char *)gPlayerSideCrawlMotionOffsets + step) * 5 << 16);
                    gex->gob_ypos +=
                        -(gex::byte_offset_ref<int>((char *)gPlayerSideCrawlMotionOffsets + step + 4) * 5 << 16);
                }
                if (gex->gob_currentFrameIndex > 3) {
                    flags = gex->gob_flags;
                    dir = gPlayerSideCrawlFacingByOrientation[(flags & 0x80000000 ? 8 : 0) | gex->gob_angle >> 21];
                    gex->gob_angle = (dir & 7) << 21;
                    flags &= 0x7fffffff;
                    gex->gob_flags = flags;
                    if (dir & 8) {
                        flags |= 0x80000000;
                        gex->gob_flags = flags;
                    }
                    InitPlayerSideCrawl(gex);
                }
            }
        }
    } else
        InitPlayerSideJump(gex);
}
}

// --- player_side_unspin ---
extern "C" {
void InitPlayerSideJump(GXObject *);
void InitPlayerSideTongueLash(GXObject *);
int player_set_collision_edges_for_orientation(GXObject *);
int player_check_and_adjust_side_crawl_support(GXObject *);
void InitPlayerSideCrawl(GXObject *);
void player_follow_moving_platform(GXObject *);
void PlayerSideUnspin(GXObject *player) {
    if (gPlayerButtonUnk10 == 0 && reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] == 0 &&
        player_check_and_adjust_side_crawl_support(player) != 0) {
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] != 0 &&
            reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] == 0) {
            InitPlayerSideTongueLash(player);
            return;
        }
        gPlayerPlayerSideCrawlAttacksStateFlag = 1;
        if (player_set_collision_edges_for_orientation(player) == 0) {
            return;
        }
        player_follow_moving_platform(player);
        int angle = player->gob_work0 + 0x8000;
        player->gob_work0 = angle;
        if (angle >= 0x10000) {
            player->gob_work0 = angle - 0x10000;
            int frame = player->gob_currentFrameIndex + 1;
            player->gob_currentFrameIndex = frame;
            if (frame > 10) {
                InitPlayerSideCrawl(player);
            } else {
                PlayerBreakSomething(player);
            }
        }
        return;
    }
    InitPlayerSideJump(player);
}
}

// --- player_skid ---
extern "C" {
extern "C" void PlayerSkid(void *player) {
    InitPlayerStand(reinterpret_cast<GXObject *>(player));
}
}

// --- player_slide45 ---
typedef unsigned int U32;
extern "C" {

void InitPlayerSlide45Jump(GXObject *);
void InitPlayerRunSkid(GXObject *);
}
extern "C" void PlayerSlide45(GXObject *player) {
    U32 flags;
    GXObject *support;
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14]) {
        InitPlayerSlide45Jump(player);
        return;
    }
    if ((reinterpret_cast<unsigned char *>(&gInputControllers)[0x00] ||
         reinterpret_cast<unsigned char *>(&gInputControllers)[0x01]) &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x08]) {
        InitPlayerRun(player);
        return;
    }
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x15]) {
        InitPlayerTailSlash(player);
        return;
    }
    if (!reinterpret_cast<unsigned char *>(&gInputControllers)[0x13]) {
        if (player->gob_work1)
            --player->gob_work1;
        support = player->rider();
        if (support) {
            flags = support->gob_work7 & 0x600;
            if (flags) {
                if (flags & 0x400)
                    flags = 0x08000000;
                else if (flags & 0x200)
                    flags = 0x04000000;
            }
        } else {
            flags =
                gTileAttributeTable[M1_GetBlockAttributeIDAtPos(gBlockAnims, player->gob_xpos, player->gob_ypos) * 8];
        }
        if (!(flags & 0x0c000006)) {
            InitPlayerRunSkid(player);
            return;
        }
        if (flags & 0x04000004) {
            player->gob_flags &= 0x7fffffff;
            if (!player->gob_work1)
                player->gob_xAccl = 0xffff0000;
        } else if (flags & 0x08000002) {
            player->gob_flags |= 0x80000000;
            if (!player->gob_work1)
                player->gob_xAccl = 0x10000;
        }
        if (++player->gob_work0 == 2) {
            player->gob_work0 = 0;
            ++player->gob_currentFrameIndex;
        }
        player_update_horizontal_motion(reinterpret_cast<GXObject *>(player));
        if (!draw_character(gBlockAnims, reinterpret_cast<GXObject *>(player))) {
            InitPlayerFall(reinterpret_cast<GXObject *>(player));
            return;
        }
    } else {
        InitPlayerTongueLash(player);
    }
}

// --- player_slide45_jump ---
extern "C" {

extern "C" void PlayerSlide45Jump(GXObject *player) {
    int frameDelay;

    frameDelay = player->gob_work0;
    if (frameDelay != 0) {
        player->gob_work0 = frameDelay - 1;
        return;
    }
    player->gob_work0 = 0;
    player->gob_currentFrameIndex = player->gob_currentFrameIndex + 1;
    if (player->gob_currentFrameIndex == 2) {
        InitPlayerStandJump(reinterpret_cast<void **>(player));
    }
}
}

// --- player_snap_to_platform_corner ---
extern "C" {
extern const char kPlayerSideCrawlCornerFlagsAssertionText[];

extern int collision_get_platform_contour_endpoints(void *, AngleEdges *, int *, int *);

void player_snap_to_platform_corner(GXObject *object, unsigned int cornerFlags) {
    AngleEdges platformEdges;
    int leftEndpoint;
    int rightEndpoint;
    int hasPlatformEdge;

    if (cornerFlags == 0xffffffff) {
        assert_fail(kPlayerSideCrawlCornerFlagsAssertionText);
        return;
    }
    hasPlatformEdge = collision_get_platform_contour_endpoints(platform_support_object, &platformEdges, &leftEndpoint,
                                                               &rightEndpoint);
    if (hasPlatformEdge != 0) {
        unsigned int b1 = cornerFlags & 1;
        if (b1 != 0) {
            object->gob_xpos = platformEdges.right - 0x1f0000;
        } else {
            object->gob_xpos = platformEdges.left;
        }
        if ((cornerFlags & 0x10) != 0) {
            object->gob_ypos = platformEdges.bottom - 0x1f0000;
            return;
        }
        if (b1 != 0) {
            object->gob_ypos = rightEndpoint;
            return;
        }
        object->gob_ypos = leftEndpoint;
    }
}
}

// --- player_spawn_splash_on_boundary_crossing ---
extern "C" {

void EFECT_MakeSplash(GXObject *gob);
void player_spawn_splash_on_boundary_crossing(GXObject *gob) {
    int previousBoundaryContact;
    int currentBoundaryContact;
    previousBoundaryContact = (gob->gob_flags2 & 0x200) != 0;
    currentBoundaryContact = (gob->gob_flags2 & 0x100) != 0;
    if (previousBoundaryContact != currentBoundaryContact) {
        if (gob->gob_flags2 & 0x100)
            EFECT_MakeSplash(gob);
        else
            EFECT_MakeSplash(gob);
    }
}
}

// --- player_stand_jump_start ---
extern "C" {

extern "C" void PlayerStandJumpStart(GXObject *player) {
    int horizontalVelocity;
    int animationDrawn;

    if (player->gob_work0 != 0) {
        player->gob_work0--;
    } else {
        player->gob_work0 = 0;
        if (++player->gob_currentFrameIndex == 2) {
            InitPlayerStandJump(reinterpret_cast<void **>(player));
            return;
        }
    }

    horizontalVelocity = player->gob_xVel;
    player->gob_xVel = (horizontalVelocity > 0) - (horizontalVelocity < 0);

    player_update_horizontal_motion(reinterpret_cast<GXObject *>(player));
    player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(player));
    player->gob_xVel = horizontalVelocity;

    animationDrawn = draw_character(gBlockAnims, reinterpret_cast<GXObject *>(player));
    if (animationDrawn == 0) {
        InitPlayerStandJump(reinterpret_cast<void **>(player));
    }
}
}
