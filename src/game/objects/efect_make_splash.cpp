#include "gex/game/object.h"
#include "gex/engine/spatial_sound.h"
#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/game/level_api.h"
extern "C" {

void EFECT_MakeSplash(GXObject *object) {
    int tileChecks;
    unsigned int probeY;
    GXObject *splash;

    if (gSplashGlob != 0) {
        probeY = (unsigned int)object->gob_ypos & 0xffe00000;
        tileChecks = 0;
        do {
            if ((GetTileFlagsAtPosition((unsigned int)object->gob_xpos, probeY) & 1) == 0)
                break;
            probeY = probeY - 0x200000;
            tileChecks = tileChecks + 1;
        } while (tileChecks < 3);
        if (tileChecks < 3) {
            splash = static_cast<GXObject *>(GOB_AddObject(0x5c, object->gob_xpos, probeY + 0x240000, gSplashGlob));
            if (splash != nullptr) {
                splash->gob_work0 = static_cast<int32_t>(0x3);
                splash->gob_state = static_cast<int32_t>(0x30);
                snd_play_object_sound_default(reinterpret_cast<void **>(splash), 0xfe);
                GOB_PutObjectInfrontOfObject(splash, reinterpret_cast<GXObject *>(object));
            }
        }
    }
}
}
