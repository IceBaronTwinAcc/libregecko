#include "gex/game/collision_api.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/player_api.h"
#include "gex/game/globals.h"
#include "gex/game/object.h"
#include "gex/game/collision.h"
#include "gex/engine/globals.h"
extern "C" {
unsigned int collision_get_wall_tile_flags(void *, unsigned int, unsigned int);
int collision_get_glue_distance_at_position(void *, void *, int, int);
void InitPlayerAirToSideCrawl(GXObject *);

int air_to_side_crawl(GXObject *player) {
    AngleEdges edge;
    int state = gTileDrawAlternateMode;

    if (gPlayerTileCollisionContactCount == state && gPlayerWallBounceVelocity == 0) {
        if ((gPlayerHorizontalVelocityBeforeWallStop > 0 &&
             reinterpret_cast<unsigned char *>(&gInputControllers)[0x01] != 0) ||
            (gPlayerHorizontalVelocityBeforeWallStop < 0 &&
             reinterpret_cast<unsigned char *>(&gInputControllers)[0x00] != 0)) {
            if (CLD_ComputeAngleEdges(player, &edge)) {
                int side = gPlayerHorizontalVelocityBeforeWallStop < 0 ? edge.left : edge.right;
                if (collision_get_wall_tile_flags(gBlockAnims, side, player->gob_ypos - 0x380000) == 0xc0000000U &&
                    collision_get_wall_tile_flags(gBlockAnims, side, player->gob_ypos - 0x80000) == 0xc0000000U) {
                    int low = collision_get_glue_distance_at_position(
                        gBlockAnims, player, side + (gPlayerHorizontalVelocityBeforeWallStop < 0 ? 0x20000 : -0x20000),
                        player->gob_ypos - 0x80000);
                    if (low > -0x12c0000 && low <= 0 && low >= -0x300000)
                        return 0;
                    int high = collision_get_glue_distance_at_position(
                        gBlockAnims, player, side + (gPlayerHorizontalVelocityBeforeWallStop < 0 ? 0x20000 : -0x20000),
                        player->gob_ypos - 0x380000);
                    if (high > -0x12c0000 && high >= 0 && high <= 0x300000)
                        return 0;
                    player->gob_xpos = side;
                    player->gob_extra180[1] = side;
                    InitPlayerAirToSideCrawl(player);
                    return 1;
                }
            }
        }
        return 0;
    }

    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x02] != 0 && player->gob_yVel <= 0 &&
        CLD_ComputeAngleEdges(player, &edge)) {
        unsigned int ceilingY = edge.top + static_cast<unsigned int>(player->gob_yVel) - 0x40000;
        if (collision_get_wall_tile_flags(gBlockAnims, player->gob_xpos, ceilingY) == 0xc0000000U) {
            player->gob_angle = (player->gob_flags & 0x80000000U) ? 0xc00000U : 0x400000U;
            player->gob_extra180[2] = ceilingY;

            int leftBlocked =
                collision_get_wall_tile_flags(gBlockAnims, player->gob_xpos - 0x180000, ceilingY) != 0xc0000000U;
            int rightBlocked =
                collision_get_wall_tile_flags(gBlockAnims, player->gob_xpos + 0x180000, ceilingY) != 0xc0000000U;
            if (leftBlocked && !rightBlocked)
                player->gob_xpos = player->gob_xpos + 0x210000 - ((player->gob_xpos + 0x80000) & 0x1f0000);
            else if (!leftBlocked && rightBlocked)
                player->gob_xpos = player->gob_xpos - 0x10000 - ((player->gob_xpos - 0x80000) & 0x1f0000);
            InitPlayerAirToSideCrawl(player);
            return 1;
        }
    }
    return 0;
}
}
