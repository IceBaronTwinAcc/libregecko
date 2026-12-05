#include "gex/game/gob.h"
#include "gex/game/object.h"
#include "gex/game/core_api.h"
#include "gex/game/object_api.h"
#include "gex/engine/script_api.h"

// --- hotspot_particle_emitter_do_it_section ---
extern "C" {

void hotspot_particle_emitter_do_it(GXObject *gob) {
    int hotspotY;
    int hotspotX;
    int randomValue;
    int i;
    int hotspotIndex;
    GXObject *spawnedObject;
    if (gob->gob_work0 == 0x200) {
        hotspotIndex = crt_generate_rand() % 4;
        gob->gob_flags2 |= 0x40;
        gob->gob_xVel += gob->gob_xAccl;
        gob->gob_yVel += gob->gob_yAccl;
        gob->gob_xpos += gob->gob_xVel;
        gob->gob_ypos += gob->gob_yVel;
        gob->gob_angle = (gob->gob_work5 + gob->gob_angle) & 0xff0000;
        if (GOB_GetHotSpot(reinterpret_cast<GXObject *>(gob), 0, hotspotIndex, &hotspotX, &hotspotY)) {
            hotspotX += gob->gob_xpos;
            hotspotY += gob->gob_ypos;
            spawnedObject = GOB_AddObject(0x5c, hotspotX, hotspotY, gScriptCurrentGlob);
            if (spawnedObject) {
                spawnedObject->gob_flags |= 0x8000;
                spawnedObject->gob_maxyVel = 0x7fff0000;
                spawnedObject->gob_yVel = 0;
                spawnedObject->gob_yAccl = 0xa000;
                spawnedObject->gob_currentFrameGroup = 0x1b;
                spawnedObject->gob_work0 = 3;
                spawnedObject->gob_state = 0x30;
                spawnedObject->gob_flags2 |= 0x40;
                GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(spawnedObject),
                                             reinterpret_cast<GXObject *>(gob));
            }
        }
        if (gob->gob_ypos > 0x2a00000 || gob->gob_xpos > 0x5800000 || gob->gob_xpos < 0xe00000)
            GOB_RemoveMapObject(reinterpret_cast<GXObject *>(gob));
    } else {
        gob->gob_flags2 |= 0x40;
        DefDoIt(gob);
        if (gob->gob_work4) {
            gob->gob_work4 = 0;
            for (i = 0; i < 6; i++) {
                if (GOB_GetHotSpot(reinterpret_cast<GXObject *>(gob), 0, i, &hotspotX, &hotspotY)) {
                    hotspotX += gob->gob_xpos;
                    hotspotY += gob->gob_ypos;
                    spawnedObject = GOB_AddObject(0xe8, hotspotX, hotspotY, gob->load_data());
                    if (spawnedObject) {
                        randomValue = crt_generate_rand();
                        spawnedObject->gob_currentFrameGroup = 3;
                        spawnedObject->gob_currentFrameIndex = i + 1;
                        spawnedObject->gob_work0 = 0x200;
                        if (randomValue % 2)
                            spawnedObject->gob_work5 = (randomValue % 16 + 8) << 16;
                        else
                            spawnedObject->gob_work5 = (8 - randomValue % 16) << 16;
                        spawnedObject->gob_yAccl = 0x10000;
                        spawnedObject->gob_yVel = (randomValue % ((hotspotY - gob->gob_ypos + 0x140000) >> 17) << 16) +
                                                  (((hotspotY - gob->gob_ypos + 0x140000) >> 17) << 16);
                        spawnedObject->gob_xAccl = 0;
                        spawnedObject->gob_xVel = (randomValue % ((hotspotX - gob->gob_xpos) >> 18) << 16) +
                                                  (((hotspotX - gob->gob_xpos) >> 18) << 16);
                        spawnedObject->set_draw_fn(object_draw_particle_overlay_with_emission);
                        spawnedObject->gob_flags2 |= 0x40;
                        GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(spawnedObject),
                                                     reinterpret_cast<GXObject *>(gob));
                    }
                }
            }
        }
    }
}
}

// --- hotspot_particle_emitter_draw_section ---
extern "C" {
void hotspot_particle_emitter_draw(GXObject *gob) {
    int xpos = gob->gob_xpos;
    int ypos = gob->gob_ypos;
    int xScale = gob->gob_xScale;
    int yScale = gob->gob_yScale;
    object_apply_depth_scale_and_draw_offset(gob);
    GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(gob));
    gob->gob_xpos = xpos;
    gob->gob_ypos = ypos;
    gob->gob_xScale = xScale;
    gob->gob_yScale = yScale;
}
}
