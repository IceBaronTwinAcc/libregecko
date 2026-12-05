#include "gex/game/voice_animation.h"
#include "gex/game/object.h"
#include "gex/engine/native_lists.h"
#include "gex/game/object_api.h"
#include "gex/game/ui_api.h"

// --- gob_set_object_display_priority ---
extern "C" {

void GOB_SetObjectDisplayPriority(GXObject *object, unsigned int displayPriority) {
    LST_Remove(object);
    LST_AddTail(&gLevelObjectLists[displayPriority], object);
    object->gob_flags = (object->gob_flags & 0xfffffff0) | displayPriority;
}
}

// --- gob_setup_movement ---

extern "C" void GOB_SetupMovement(char *object) {
    GXObject *obj = reinterpret_cast<GXObject *>(object);
    if (obj->gob_work7 & 2) {
        obj->gob_state = 1;
        obj->gob_maxyVel = 0x000e0000;
        obj->gob_yAccl = 0x00012000;
        obj->gob_yVel = 0;
        obj->gob_xAccl = 0;
        obj->gob_maxxVel = 0x50000;
        obj->gob_xVel = obj->gob_work1;
        object_step_physics_xy(reinterpret_cast<void **>(obj));
        return;
    }
    object_setup_movement_mode_two(object);
}

// --- gob_update_work_state ---

extern "C" void GOB_UpdateWorkState(GXObject *gob) {
    int old = gob->gob_work6;
    if (gob->gob_work4 == 0x10)
        gob->gob_work6 = 1;
    else if (gob->gob_work4 == 0xe)
        gob->gob_work6 = 2;
    else if (gob->gob_work4 == 0xc)
        gob->gob_work6 = 3;
    else if (gob->gob_work4 == 0x70)
        gob->gob_work6 = 4;
    else {
        gob->gob_work6 = 5;
        if (gob->gob_work4 != 0x12)
            gob->gob_work6 = 0;
    }
    if (old != gob->gob_work6)
        gResultsVoiceAnimations[gob->gob_work6].value = 0;
}
