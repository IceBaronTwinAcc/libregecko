#include "gex/game/input_api.h"
#include "gex/game/gob.h"
#include "gex/game/object.h"
extern "C" {

extern "C" void PlayerStartWalkImpl(GXObject *);

extern "C" void InitPlayerWalk(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_xVel = (reinterpret_cast<unsigned char *>(&gInputControllers)[0x00] != 0) ? -0x30000 : 0x30000;
    PlayerStartWalkImpl(player);
}
}
