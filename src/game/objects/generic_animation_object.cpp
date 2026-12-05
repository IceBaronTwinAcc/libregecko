#include "gex/game/gob.h"
#include "gex/game/object.h"
#include "gex/engine/glob_scripts.h"
#include "gex/game/object_api.h"

// --- generic_animation_object_clid_section ---
extern "C" {
extern "C" void generic_animation_object_clid() {}
}

// --- generic_animation_object_do_it_section ---

extern "C" void generic_animation_object_do_it(GXObject *object) {
    int updatedFramePhase;
    int updateResult;
    object->gob_xold = object->gob_xpos;
    object->gob_yold = object->gob_ypos;
    object->gob_oldFlags = object->gob_flags;
    object->gob_oldGroup = object->gob_currentFrameGroup;
    object->gob_oldIndex = object->gob_currentFrameIndex;
    object->gob_leftEdge = 0;
    object->gob_rightEdge = 0;
    object->gob_topEdge = 0;
    object->gob_bottomEdge = 0;
    object->gob_flags2 ^= ((object->gob_flags2 * 2) ^ object->gob_flags2) & 0x200;
    object->gob_flags2 &= 0xfffffeffu;
    updateResult = OBI_CheckRemoveObject(reinterpret_cast<GXObject *>(object));
    if (updateResult == 0 && object->gob_work0 != 0) {
        updatedFramePhase = object->gob_work1 + object->gob_work0;
        object->gob_work1 = updatedFramePhase;
        if (updatedFramePhase >= 0x10000) {
            object->gob_work1 = updatedFramePhase - 0x10000;
            object->gob_currentFrameIndex = object->gob_currentFrameIndex + 1;
        }
    }
    if (object->gob_f114 == -1) {
        object->gob_f110 = 0;
    }
    object->gob_f114 = -1;
}

// --- generic_animation_object_draw_section ---
extern "C" {

extern "C" void generic_animation_object_draw(GXObject *object) {
    if (object->gob_flags2 & 0x40000) {
        GOB_RezzifyObject(reinterpret_cast<GXObject *>(object));
    }
    GOB_DisplayObject(reinterpret_cast<GXObject *>(object));
}
}

// --- generic_animation_object_init_section ---
extern "C" void generic_animation_object_init(GXObject *object) {
    auto *scripts = gex::first_glob_script_set(object->load_data());
    if (auto *first = gex::glob_script_target(scripts, 0)) {
        object->set_script_ptr(0, first);
        if (auto *second = gex::glob_script_target(scripts, 1))
            object->set_script_ptr(1, second);
        object->gob_work0 = 0;
        return;
    }
    if (object->gob_work0 == 0) {
        object->gob_work0 = 0x4000;
    }
}
