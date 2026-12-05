#include "gex/game/collision_api.h"
#include "gex/game/gob.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"
#include "gex/game/level_api.h"
#include "gex/game/globals.h"
#include "gex/game/object.h"
extern "C" {
void PlayerStopFall(void **);

void InitPlayerStopFall(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(reinterpret_cast<void **>(player)));
    player->gob_yVel = 0;
    player->gob_xVel = 0;
    player->gob_xAccl = 0;
    player->gob_state = static_cast<int32_t>(0x2a);
    player->gob_maxxVel = static_cast<int32_t>(0x90000);
    player->gob_work0 = 0;
    GX_ResetRotAndScale(reinterpret_cast<GXObject *>(reinterpret_cast<void **>(player)));
    gPlayerPlayerStopFallTongueStateStateFlag = 1;
    if (player->gob_currentFrameGroup == 0x27) {
        EFECT_AddPuff((int)player->gob_xpos + 0xa0000, (int)player->gob_ypos,
                      (unsigned int)player->gob_flags & 0x80000000, (int)player->gob_angle,
                      (unsigned int)player->gob_flags & 0xf);
        EFECT_AddPuff((int)player->gob_xpos - 0xa0000, (int)player->gob_ypos,
                      (unsigned int)player->gob_flags & 0x80000000, (int)player->gob_angle,
                      (unsigned int)player->gob_flags & 0xf);
    }
    player->gob_currentFrameGroup = static_cast<int32_t>(0x27);
    player->gob_currentFrameIndex = static_cast<int32_t>(6);
    draw_character(gBlockAnims, reinterpret_cast<GXObject *>(reinterpret_cast<void **>(player)));
    PlayerStopFall(reinterpret_cast<void **>(player));
}
}
