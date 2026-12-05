#include "gex/game/player_api.h"
#include "gex/game/globals.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object.h"
#include "gex/game/collision.h"
#include "gex/game/level_state.h"
#include "gex/game/level_blocks.h"
extern "C" {

void player_follow_moving_platform(GXObject *);
int player_check_and_adjust_side_crawl_support(GXObject *);
void InitPlayerSideJump(GXObject *);
void InitPlayerSideTongueLash(GXObject *);
void InitPlayerSideSpin(GXObject *);
int collision_get_platform_contour_endpoints(void *, AngleEdges *, int *, int *);
unsigned int collision_get_wall_tile_flags(const gex::LevelState *, unsigned int, unsigned int);
void player_init_inside_corner_turn(GXObject *, int, int);
void InitPlayerSideGetup(GXObject *);
void InitPlayerSideOutside90Trans(GXObject *);
void player_init_inside_corner_turn_from_floor(GXObject *);
void InitPlayerDuck(GXObject *);
void InitPlayerSideUTurn(GXObject *);
void PlayerPlatSideCrawl(GXObject *player) {
    unsigned int u1, u2, u3, t;
    int idle;
    int r, step;
    int local3c, local30, local2c;
    AngleEdges edges;
    player_follow_moving_platform(player);
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] || gPlayerButtonUnk10 ||
        (r = player_check_and_adjust_side_crawl_support(player)) == 0) {
        InitPlayerSideJump(player);
        return;
    }
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x13]) {
        InitPlayerSideTongueLash(player);
        return;
    }
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x15]) {
        InitPlayerSideSpin(player);
        return;
    }
    local3c = 0;
    step = (-(unsigned int)(reinterpret_cast<unsigned char *>(&gInputControllers)[8] == 0) & 0xfffe0000) + 0x70000;
    idle = 0;
    r = collision_get_platform_contour_endpoints(platform_support_object, &edges, &local2c, &local30);
    if (!r) {
        InitPlayerFalling(reinterpret_cast<void **>(player));
        return;
    }
    u2 = player->gob_xpos;
    u3 = player->gob_ypos;
    switch (((player->gob_flags & 0x80000000U) >> 0x1c) | (player->gob_angle >> 0x15)) {
    case 0:
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[2]) {
            u1 = (u3 - step) - 0x180000;
            t = collision_get_wall_tile_flags(gBlockAnims, u2, u1);
            if (t == 0xc0000000) {
                platform_support_object = 0;
                player_init_inside_corner_turn(player, 0, 1);
            } else if ((int)u1 < local30) {
                platform_support_object = 0;
                InitPlayerSideGetup(player);
            } else {
                player->gob_xpos = u2;
                player->gob_ypos = u3 - step;
                local3c = 1;
            }
            break;
        }
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[3]) {
            InitPlayerSideUTurn(player);
        } else {
            idle = 1;
        }
        break;
    default:
        break;
    case 2:
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[1]) {
            u1 = u2 + step + 0x180000;
            t = collision_get_wall_tile_flags(gBlockAnims, u1, u3);
            if (t == 0xc0000000) {
                platform_support_object = 0;
                player_init_inside_corner_turn(player, 1, 0);
            } else if ((int)u1 < edges.right) {
                player->gob_xpos = u2 + step;
                player->gob_ypos = u3;
                local3c = 1;
            } else
                InitPlayerSideOutside90Trans(player);
            break;
        }
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0]) {
            InitPlayerSideUTurn(player);
        } else {
            idle = 1;
        }
        break;
    case 4:
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[3]) {
            step = u3 + step;
            u3 = u2 + 0x10000;
            r = gex::object_block_contour(gBlockAnims, u3, step + 0x180000);
            if (r != 0) {
                r = M1_GetContourDataFromID(reinterpret_cast<const gex::LevelState *>(gBlockAnims), r, u3 & 0x1f0000);
                if (r != 0 && r - 0x10000 <= (int)((step + 0x180000U) & 0x1f0000)) {
                    player_init_inside_corner_turn_from_floor(player);
                    return;
                }
            }
            r = gex::object_block_contour(gBlockAnims, u3, step - 0x80000U);
            if (r != 0) {
                r = M1_GetContourDataFromID(reinterpret_cast<const gex::LevelState *>(gBlockAnims), r, u3 & 0x1f0000);
                if (r != 0 && (((step - 0x80000U) & 0xffe00000) + r - 0x10000 <= step + 0x180000U)) {
                    player_init_inside_corner_turn_from_floor(player);
                    return;
                }
            }
            if ((int)(step + 0x180000) < edges.bottom) {
                player->gob_xpos = u2;
                player->gob_ypos = step;
                local3c = 1;
            } else
                InitPlayerSideOutside90Trans(player);
            break;
        }
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[2]) {
            InitPlayerSideUTurn(player);
        } else {
            idle = 1;
        }
        break;
    case 6:
        InitPlayerStand(reinterpret_cast<GXObject *>(player));
        break;
    case 8:
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[2]) {
            u1 = (u3 - step) - 0x180000;
            t = collision_get_wall_tile_flags(gBlockAnims, u2, u1);
            if (t == 0xc0000000) {
                platform_support_object = 0;
                player_init_inside_corner_turn(player, 0, 1);
            } else if (local2c < (int)u1) {
                player->gob_xpos = u2;
                player->gob_ypos = u3 - step;
                local3c = 1;
            } else
                InitPlayerSideGetup(player);
            break;
        }
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[3]) {
            InitPlayerSideUTurn(player);
        } else {
            idle = 1;
        }
        break;
    case 10:
        InitPlayerDuck(player);
        break;
    case 12:
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[3]) {
            step = u3 + step;
            u3 = u2 - 0x10000;
            u1 = step + 0x180000;
            r = gex::object_block_contour(gBlockAnims, u3, u1);
            if (r != 0) {
                r = M1_GetContourDataFromID(reinterpret_cast<const gex::LevelState *>(gBlockAnims), r, u3 & 0x1f0000);
                if (r != 0 && r - 0x10000 <= (int)(u1 & 0x1f0000)) {
                    player_init_inside_corner_turn_from_floor(player);
                    return;
                }
            }
            r = gex::object_block_contour(gBlockAnims, u3, step - 0x80000U);
            if (r != 0) {
                r = M1_GetContourDataFromID(reinterpret_cast<const gex::LevelState *>(gBlockAnims), r, u3 & 0x1f0000);
                if (r != 0 && (((step - 0x80000U) & 0xffe00000) + r - 0x10000 <= u1)) {
                    player_init_inside_corner_turn_from_floor(player);
                    return;
                }
            }
            if ((int)u1 < edges.bottom) {
                player->gob_xpos = u2;
                player->gob_ypos = step;
                local3c = 1;
            } else
                InitPlayerSideOutside90Trans(player);
            break;
        }
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[2]) {
            InitPlayerSideUTurn(player);
        } else {
            idle = 1;
        }
        break;
    case 14:
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0]) {
            u1 = (u2 - step) - 0x180000;
            t = collision_get_wall_tile_flags(gBlockAnims, u1, u3);
            if (t == 0xc0000000) {
                platform_support_object = 0;
                player_init_inside_corner_turn(player, 1, 0);
            } else if (edges.left < (int)u1) {
                player->gob_xpos = u2 - step;
                player->gob_ypos = u3;
                local3c = 1;
            } else
                InitPlayerSideOutside90Trans(player);
            break;
        }
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[1]) {
            InitPlayerSideUTurn(player);
        } else {
            idle = 1;
        }
        break;
    }
    if (idle) {
        if (player->gob_currentFrameGroup != 0x58) {
            player->gob_currentFrameGroup = 0x58;
            player->gob_currentFrameIndex = 0;
            player->gob_work0 = 0;
        }
        r = player->gob_work0;
        step = r + 0x4000;
        player->gob_work0 = step;
        if (step > 0x10000) {
            player->gob_work0 = r - 0xc000;
            player->gob_currentFrameIndex = player->gob_currentFrameIndex + 1;
            return;
        }
    } else if (local3c) {
        if (player->gob_currentFrameGroup != 0x49) {
            player->gob_currentFrameGroup = 0x49;
            player->gob_currentFrameIndex = 0;
            player->gob_work0 = 0;
        }
        r = player->gob_work0;
        step = r + 0x10000;
        player->gob_work0 = step;
        if (step > 0x10000) {
            player->gob_work0 = r;
            local3c = local3c + player->gob_currentFrameIndex;
            player->gob_currentFrameIndex = local3c;
            if (local3c < 0) {
                player->gob_currentFrameIndex = 7;
                gPlayerVoicePlaybackDelay = 0x6b;
                return;
            }
            if (7 < local3c) {
                gPlayerVoicePlaybackDelay = 0x6b;
                return;
            }
        }
    }
}
}
