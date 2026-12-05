#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/game/object.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"

namespace {
GXObject *&orbiting_effect_primary_object() {
    return *reinterpret_cast<GXObject **>(&::gObjectOb258Pointer);
}
GXObject *&orbiting_effect_secondary_object() {
    return *reinterpret_cast<GXObject **>(&::gObjectOb258PointerSlot2);
}
GXObject *&camera_scroll_effect_object() {
    return *reinterpret_cast<GXObject **>(&::gObjectOb259Pointer);
}
GXObject **orbiting_effect_particle_objects() {
    return reinterpret_cast<GXObject **>(&::gObject258TrackedEffectObjects[0]);
}
} // namespace

// --- orbiting_effect_controller_clid_section ---
// This collision callback forwards both arguments without accessing their layout.
extern "C" {
void orbiting_effect_controller_clid(void *object, int *collision) {
    DefHit(reinterpret_cast<GXObject *>(object), reinterpret_cast<int *>(collision));
}
}

// --- orbiting_effect_controller_do_it_section ---
extern "C" {

void object_draw_particle_overlay_at_camera_relative_x(GXObject *gob);
void object_258_spawn_auxiliary_objects(GXObject *gob);

void orbiting_effect_controller_do_it(GXObject *gob) {
    int i;
    if (orbiting_effect_primary_object())
        orbiting_effect_primary_object()->gob_xpos = gCameraXPosition + 0xa00000;
    if (!--gObject258EffectTimer) {
        gob->set_draw_fn(static_cast<GXDrawCallback>(nullptr));
        gob->set_clid_fn(static_cast<GXClidCallback>(nullptr));
        gObject258EffectTimer = 1;
        return;
    }
    if (gob->gob_work0 == 0x40) {
        DefDoIt(orbiting_effect_secondary_object());
        if (orbiting_effect_secondary_object()->draw_fn() == object_draw_particle_overlay_at_camera_relative_x)
            return;
        switch (orbiting_effect_secondary_object()->gob_work1) {
        case 1:
            gObject258EffectEnabled = 1;
            orbiting_effect_secondary_object()->gob_work3 = 0xc9;
            break;
        case 2:
            for (i = 0; i < 6; i++) {
                orbiting_effect_particle_objects()[i]->gob_work1 = i * 43;
                orbiting_effect_particle_objects()[i]->gob_work2 = i * 43;
                orbiting_effect_particle_objects()[i]->gob_currentFrameIndex = 1;
                if (i >= 4) {
                    if (orbiting_effect_particle_objects()[i] && orbiting_effect_secondary_object())
                        GOB_PutObjectBehindObject(orbiting_effect_particle_objects()[i],
                                                  orbiting_effect_secondary_object());
                } else {
                    if (orbiting_effect_particle_objects()[i] && camera_scroll_effect_object())
                        GOB_PutObjectInfrontOfObject(
                            reinterpret_cast<GXObject *>(orbiting_effect_particle_objects()[i]),
                            reinterpret_cast<GXObject *>(camera_scroll_effect_object()));
                }
                orbiting_effect_particle_objects()[i]->gob_flashTime = 100;
            }
            gObject258EffectYPosition = 0xdc0000;
            gObject258EffectActive = 1;
            gObjectOb261SwingAngle = 0x10;
            gObjectOb261EffectScale = 0x180000;
            gObject258EffectInitialized = 0;
            gObject258EffectPhase = 0;
            gObject261EffectActive = 0;
            break;
        case 3:
            for (i = 0; i < 6; i++)
                orbiting_effect_particle_objects()[i]->gob_flashTime = 100;
            gObject258EffectOffsetY = 0xa000;
            gObject258EffectScale = 1;
            gObject258EffectOffsetX = 0;
            gObject258EffectPhase = 0;
            gObject258EffectInitialized = 0;
            break;
        case 4:
            orbiting_effect_secondary_object()->gob_flags2 |= 0x20000;
            orbiting_effect_secondary_object()->set_draw_fn(object_draw_particle_overlay_at_camera_relative_x);
            orbiting_effect_secondary_object()->gob_work1 = 0;
            orbiting_effect_secondary_object()->gob_work2 = 0;
            gObject258EffectVisible = 1;
            object_258_spawn_auxiliary_objects(gob);
            gObject258EffectTimer = 0x1e;
            break;
        case 5:
            gObject258EffectWorkValue = orbiting_effect_secondary_object()->gob_work2;
            break;
        }
        if (orbiting_effect_secondary_object()->gob_work1)
            orbiting_effect_secondary_object()->gob_work1 = 0;
    } else
        DefDoIt(gob);
}
}

// --- orbiting_effect_controller_draw_section ---

extern "C" void orbiting_effect_controller_draw(GXObject *object) {
    uint32_t savedColor;

    object->gob_xpos = object->gob_work5 + gCameraXPosition;
    if (--object->gob_flashTime < 0) {
        GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(object));
        return;
    }
    if (object->gob_flashTime % 2) {
        GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(object));
        return;
    }
    savedColor = object->gob_rect;
    object->gob_rect = 0x1d001d00;
    GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(object));
    object->gob_rect = savedColor;
}

// --- orbiting_effect_controller_init_section ---
extern "C" {

extern int gObject258EffectDrawCount;

void orbiting_effect_controller_init(GXObject *gob, int flag) {
    if (gob->gob_work0 == 0x40) {
        if (flag)
            orbiting_effect_secondary_object() = 0;
        else {
            gob->gob_removeRadius = 0x30000000;
            gob->gob_currentFrameGroup = 0;
            gob->gob_currentFrameIndex = 0;
            orbiting_effect_secondary_object() = GOB_AddObject(0x102, gob->gob_xpos, gob->gob_ypos, gob->load_data());
            if (orbiting_effect_secondary_object()) {
                orbiting_effect_secondary_object()->gob_currentFrameGroup = 0;
                orbiting_effect_secondary_object()->gob_currentFrameIndex = 0;
                orbiting_effect_secondary_object()->set_doit_fn(static_cast<GXDoItCallback>(nullptr));
                gob->set_draw_fn(static_cast<GXDrawCallback>(nullptr));
                gob->set_clid_fn(static_cast<GXClidCallback>(nullptr));
                orbiting_effect_secondary_object()->gob_removeRadius = 0x30000000;
            }
            if (camera_scroll_effect_object() && orbiting_effect_secondary_object())
                GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(camera_scroll_effect_object()),
                                             reinterpret_cast<GXObject *>(orbiting_effect_secondary_object()));
            gObject258EffectActive = 0;
            gObject258EffectInitialized = 0;
            gObject258EffectPhase = 0;
            gObject258EffectDrawCount = 0;
            gObject258EffectScale = 0;
            gObject258EffectDrawState = 0;
            gObject258EffectVariant = 0;
            gObject258EffectYPosition = 0;
            gObject258EffectOffsetX = 0;
            gObject258EffectOffsetY = 0;
            gObject258EffectFrame = 0;
            gObject258EffectLoopState = 0;
            gObject261EffectActive = 0;
            gObjectOb261SwingAngle = 0;
            gObject258EffectElapsedTime = 0;
            gObject258EffectWorkValue = 0;
            gObject258EffectEnabled = 0;
            gObject258EffectVisible = 0;
            gObjectOb261EffectScale = 0x180000;
            gObject258EffectTimer = 0;
            GOB_SetObjectDisplayPriority(reinterpret_cast<GXObject *>(gob), 0);
            orbiting_effect_primary_object() = 0;
        }
    }
    if (!flag)
        DefInit(reinterpret_cast<GXObject *>(gob), 0);
}
}
