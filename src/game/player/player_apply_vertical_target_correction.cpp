#include "gex/game/object.h"
#include "gex/game/globals.h"

extern "C" int abs(int);

extern "C" void player_apply_vertical_target_correction(GXObject *player) {
    int playerY;
    int verticalVelocity;
    int distance;
    int divisor;
    int velocityAdjustment;

    if (gPlayerOb271StateFlag != 0) {
        distance = abs(gObject271ContactXPosition - player->gob_xpos) - 0xa0000;
        if (distance <= 0) {
            distance = 0;
        }

        playerY = player->gob_ypos;
        divisor = gPlayerOb271StateFlagSlot2 - playerY;
        if (divisor < 0) {
            divisor -= distance;
            if (divisor >= -1) {
                divisor = -1;
            }
        } else {
            divisor += distance;
            if (divisor <= 1) {
                divisor = 1;
            }
        }

        if (divisor >= 0x300000) {
            divisor = 0x300000;
        }
        if (divisor <= -0x300000) {
            divisor = -0x300000;
        }

        divisor >>= 16;
        if (divisor == 0) {
            divisor = 1;
        }

        verticalVelocity = player->gob_yVel;
        if ((verticalVelocity >= 0x40000) || ((velocityAdjustment = 0), (verticalVelocity <= 0))) {
            velocityAdjustment = ((int)((unsigned int)verticalVelocity & 0xffffff0fU)) >> 4;
        }

        if (gPlayerOb271StateFlagSlot3 != 0) {
            if ((kPlayerMotionStateFlags[player->gob_state] & 0x20U) != 0) {
                player->gob_yVel = verticalVelocity + (0x280000 / divisor + velocityAdjustment);
                return;
            }
            player->gob_ypos = playerY + 0x280000 / divisor;
            return;
        }

        if ((kPlayerMotionStateFlags[player->gob_state] & 0x20U) != 0) {
            player->gob_yVel = verticalVelocity + (-0x280000 / divisor - velocityAdjustment);
            return;
        }
        player->gob_ypos = playerY + -0x280000 / divisor;
    }
}
