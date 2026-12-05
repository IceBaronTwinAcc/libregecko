#include "gex/game/object.h"
#include "gex/game/gob.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"
#include "gex/engine/script_api.h"

extern "C" void EFECT_AddPuff(int x, int y, unsigned int flags, int angle, unsigned int priority) {
    GXObject *puff = GOB_AddObject(0x5c, x, y, gScriptCurrentGlob);
    if (puff) {
        puff->gob_flags |= flags | 0xc000;
        puff->gob_maxxVel = 0x7fff0000;
        puff->gob_xVel = (flags & 0x80000000) ? -0x10000 : 0x10000;
        puff->gob_xAccl = 0;
        puff->gob_maxyVel = 0x7fff0000;
        puff->gob_yVel = -0x8000;
        puff->gob_yAccl = 0;
        puff->gob_angle = angle;
        puff->gob_currentFrameGroup = 0x18;
        puff->gob_work0 = 3;
        puff->gob_state = 0x30;
        GOB_SetObjectDisplayPriority(reinterpret_cast<GXObject *>(puff), priority);
        if (gPlayerObject->gob_flags2 & 0x40)
            puff->gob_flags2 |= 0x40;
    }
}
