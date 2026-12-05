#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/game/object.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"

namespace {
GXObject *&camera_scroll_effect_object() {
    return *reinterpret_cast<GXObject **>(&::gObjectOb259Pointer);
}
GXObject *&orbiting_effect_secondary_object() {
    return *reinterpret_cast<GXObject **>(&::gObjectOb258PointerSlot2);
}
} // namespace

// --- camera_scroll_effect_do_it_section ---
extern "C" {

extern int gObjectOb259StateValue;
extern int gObjectEffectUpdateState;

int abs(int);
void camera_scroll_effect_do_it(void) {
    if (gObject258EffectVisible != 0) {
        if (gObject258EffectElapsedTime > 0)
            gObject258EffectElapsedTime -= 0x8000;
        else
            gObject258EffectElapsedTime += 0x8000;
        if (gObject258EffectElapsedTime >= 0 && gObject258EffectElapsedTime < 0x8000) {
            gCameraLevelIntroEnabled = 0;
            gObject258EffectElapsedTime = 1;
            gObject259CameraScrollOffset = 1;
            gObject258EffectVisible = 0;
            gObject258EffectEnabled = 0;
        }
    } else if (gObject258EffectEnabled != 0) {
        gObject258EffectElapsedTime += gObjectOb259StateValue;
        const int upper = gObject258EffectWorkValue;
        gCameraLevelIntroEnabled = 1;
        if (upper < gObject258EffectElapsedTime)
            gObject258EffectElapsedTime = upper;
        else {
            const int lower = -gObject258EffectWorkValue;
            if (gObject258EffectElapsedTime < lower)
                gObject258EffectElapsedTime = lower;
        }
        if (gCameraXPosition < 0x1400000)
            gObjectOb259StateValue = 0x8000;
        else if (gCameraXPosition > 0x6400000)
            gObjectOb259StateValue = -0x8000;
    }
    if (--gObjectEffectUpdateState < 0) {
        if (gObject258EffectElapsedTime != 0)
            camera_scroll_effect_object()->gob_currentFrameIndex += gObject258EffectElapsedTime > 0 ? 1 : -1;
        if (camera_scroll_effect_object()->gob_currentFrameIndex == -1)
            camera_scroll_effect_object()->gob_currentFrameIndex = 9;
        else if (camera_scroll_effect_object()->gob_currentFrameIndex == 10)
            camera_scroll_effect_object()->gob_currentFrameIndex = 0;
        if (gObject258EffectElapsedTime != 0)
            gObjectEffectUpdateState = (0x30000 / abs(gObject258EffectElapsedTime)) * 2;
        else
            gObjectEffectUpdateState = 30;
        if (gObjectEffectUpdateState > 30)
            gObjectEffectUpdateState = 30;
    }
    gObject259CameraScrollOffset = gObject258EffectElapsedTime;
    gLevelOb259Counter += gObject258EffectElapsedTime;
}
}

// --- camera_scroll_effect_draw_section ---
extern "C" {

extern "C" void camera_scroll_effect_draw(GXObject *object) {
    camera_scroll_effect_object()->gob_xpos = gCameraXPosition + 0xa00000;
    camera_scroll_effect_object()->gob_ypos = 0xe10000;
    GOB_DisplayObject(reinterpret_cast<GXObject *>(object));
}
}

// --- camera_scroll_effect_init_section ---
extern "C" {

void camera_scroll_effect_init(GXObject *object, int initFlag) {
    if (object->gob_work0 == 0x100) {
        if (initFlag != 0) {
            camera_scroll_effect_object() = nullptr;
            return;
        }
        camera_scroll_effect_object() = GOB_AddObject(0x103, object->gob_xpos, object->gob_ypos, object->load_data());
        if (camera_scroll_effect_object() != nullptr) {
            camera_scroll_effect_object()->gob_currentFrameGroup = 0;
            camera_scroll_effect_object()->gob_currentFrameIndex = 0;
            camera_scroll_effect_object()->set_doit_fn(static_cast<GXDoItCallback>(nullptr));
            if (camera_scroll_effect_object() != nullptr && orbiting_effect_secondary_object() != nullptr) {
                GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(camera_scroll_effect_object()),
                                             reinterpret_cast<GXObject *>(orbiting_effect_secondary_object()));
            }
        }
        gLevelOb259StateFlag = 0;
        object->gob_currentFrameGroup = 0;
        object->set_draw_fn(static_cast<GXDrawCallback>(nullptr));
        gCameraLevelIntroEnabled = 0;
        gObject258EffectElapsedTime = 1;
        gObject259CameraScrollOffset = 1;
        GOB_SetObjectDisplayPriority(reinterpret_cast<GXObject *>(object), 0);
    }
}
}
