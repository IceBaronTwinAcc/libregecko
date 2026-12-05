#include "gex/game/collision_api.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"
#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/game/object.h"
extern "C" {

extern void PlayerRunStopFall(GXObject *);
void InitPlayerRunStopFall(GXObject *gob) {
    GOB_ResetState(reinterpret_cast<GXObject *>(gob));
    gob->gob_state = 0x2c;
    gob->gob_currentFrameGroup = 0x28;
    gob->gob_currentFrameIndex = 5;
    gob->gob_maxxVel = 0x90000;
    gob->gob_yVel = 0;
    gob->gob_work0 = 3;
    GX_ResetRotAndScale(reinterpret_cast<GXObject *>(gob));
    if (!reinterpret_cast<unsigned char *>(&gInputControllers)[0] &&
        !reinterpret_cast<unsigned char *>(&gInputControllers)[1]) {
        gob->gob_xVel = 0;
        gob->gob_xAccl = 0;
    }
    gPlayerPlayerStopFallTongueStateStateFlag = 1;
    draw_character(gBlockAnims, reinterpret_cast<GXObject *>(gob));
    EFECT_AddPuff(gob->gob_xpos + 0xa0000, gob->gob_ypos, gob->gob_flags & 0x80000000, gob->gob_angle,
                  gob->gob_flags & 0xf);
    EFECT_AddPuff(gob->gob_xpos - 0xa0000, gob->gob_ypos, gob->gob_flags & 0x80000000, gob->gob_angle,
                  gob->gob_flags & 0xf);
    PlayerRunStopFall(gob);
}
}
