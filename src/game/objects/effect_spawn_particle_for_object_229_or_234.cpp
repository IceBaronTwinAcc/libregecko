#include "gex/game/gob.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/engine/script_api.h"
extern "C" {

void effect_spawn_particle_for_object_229_or_234(GXObject *parent, int mode) {
    GXObject *particle = GOB_AddObject(0x5c, parent->gob_xpos, parent->gob_ypos, gScriptCurrentGlob);
    if (particle != 0) {
        if (mode == 0) {
            particle->gob_flags |= 0xc000;
            particle->gob_maxxVel = 0x7fff0000;
            particle->gob_xVel = UTL_ReallyRandom(2) ? UTL_ReallyRandom(0x30000) : -UTL_ReallyRandom(0x30000);
            particle->gob_maxyVel = 0x7fff0000;
            particle->gob_yVel = UTL_ReallyRandom(2) ? UTL_ReallyRandom(0x30000) : -UTL_ReallyRandom(0x30000);
            particle->gob_work0 = 3;
        } else {
            particle->gob_work0 = 8;
        }
        particle->gob_currentFrameGroup = 0x20;
        particle->gob_state = 0x30;
        if ((parent->gob_flags2 & 0x40) != 0)
            particle->gob_flags2 |= 0x40;
        GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(particle), reinterpret_cast<GXObject *>(parent));
    }
}
}
