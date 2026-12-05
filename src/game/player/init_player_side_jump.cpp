#include "gex/game/input_api.h"
#include "gex/game/player_api.h"
#include "gex/game/gob.h"
#include "gex/engine/audio_api.h"

#include "gex/game/object.h"

#include "gex/game/globals.h"

extern "C" int player_check_and_adjust_side_crawl_support(GXObject *);

extern "C" void PlayerSideJump(GXObject *);
extern "C" unsigned int gPlayerSideJumpCollisionMaskByOrientation[];
extern "C" int gPlayerSideJumpParametersByOrientation[];

extern "C" void InitPlayerSideJump(GXObject *player) {
    int boolean_1;
    unsigned int tileAttributes;
    int jumpSpeedParameter;
    unsigned int directionIndex;
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    tileAttributes = player_probe_facing_tile_attribute_57(player);
    if (tileAttributes != 0 && player_check_and_adjust_side_crawl_support(player) != 0)
        return;
    player->gob_state = 77;
    player->gob_currentFrameGroup = 86;
    player->gob_currentFrameIndex = 0;
    player->gob_work0 = 0;
    player->gob_work2 = 0;
    player->gob_xVel = 0;
    player->gob_yVel = 0;
    player->gob_xAccl = 0;
    player->gob_maxxVel = 0xA0000;
    player->gob_maxyVel = 0xE0000;
    player->gob_yAccl = 0x14000;
    directionIndex = ((unsigned int)player->gob_flags & 0x80000000U ? 8 : 0) | player->gob_angle >> 21;
    tileAttributes = gPlayerSideJumpCollisionMaskByOrientation[directionIndex * 3];
    jumpSpeedParameter = gPlayerSideJumpParametersByOrientation[directionIndex * 3];
    if ((((tileAttributes & 0x1000U) == 0) || (reinterpret_cast<unsigned char *>(&gInputControllers)[0x00] == 0)) &&
        (((tileAttributes & 0x100U) == 0) || (reinterpret_cast<unsigned char *>(&gInputControllers)[0x01] == 0)))
        boolean_1 = 0;
    else
        boolean_1 = 1;
    player->gob_work3 = gPlayerSideJumpParametersByOrientation[directionIndex * 3 + 1];
    if ((tileAttributes & 0x1000U) != 0)
        player->gob_xVel = boolean_1 ? -0xA0000 : -0x10000;
    if ((tileAttributes & 0x100U) != 0)
        player->gob_xVel = boolean_1 ? 0xA0000 : 0x10000;
    if ((tileAttributes & 0x10U) != 0)
        player->gob_yVel = boolean_1 ? -0x100000 : -0x80000;
    if ((tileAttributes & 1U) != 0)
        player->gob_yVel = boolean_1 ? 0xA0000 : 0x80000;
    if ((tileAttributes & 0x10000U) != 0)
        player->gob_yVel += reinterpret_cast<unsigned char *>(&gInputControllers)[0x02] ? -0x100000 : -0x80000;
    if (gPlayerCollisionTileResolutionLethalContactsState != 0) {
        player->gob_xVel = (player->gob_xVel >> 8) * 0x180;
        player->gob_yVel = (player->gob_yVel >> 8) * 0x180;
    }
    player->gob_work1 = (jumpSpeedParameter * 0x10000) / 8;
    VFX_Play(12);
    platform_support_object = 0;
    player->gob_work4 = player->gob_xVel;
    player->gob_work5 = player->gob_yVel;
    gPlayerSideJumpVelocity = -0x20000;
    player->gob_oldContourDist = -0x20000;
    PlayerSideJump(player);
}
