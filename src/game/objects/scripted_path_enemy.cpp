#include "gex/game/object.h"
#include "gex/engine/glob_scripts.h"
#include "gex/game/collision_api.h"
#include "gex/game/gob.h"
#include "gex/game/object_api.h"

// --- scripted_path_enemy_clid_section ---
// This collision callback forwards both arguments without accessing their layout.
extern "C" {
void scripted_path_enemy_clid(void *object, unsigned int *collision) {
    CLID_GenericPlat(reinterpret_cast<GXObject *>(object), reinterpret_cast<CollisionEvent *>(collision));
}
}

// --- scripted_path_enemy_do_it_section ---
extern "C" unsigned char *GOB_RunScript(GXObject *, EncounterScript *, unsigned char *);

extern "C" void scripted_path_enemy_do_it(GXObject *object) {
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
    object->gob_flags2 ^= ((object->gob_flags2 * 2 ^ object->gob_flags2) & 0x200);
    object->gob_flags2 &= 0xfffffeff;
    updateResult = OBI_CheckRemoveObject(reinterpret_cast<GXObject *>(object));
    if (updateResult == 0) {
        if (object->gob_work3 != 0) {
            object_advance_motion_path(reinterpret_cast<GXObject *>(object));
        }
        if (object->script_ptr(0)) {
            object->set_script_ptr(
                0, GOB_RunScript(object, &object->gob_scripts[0], static_cast<unsigned char *>(object->script_ptr(0))));
        }
        if (object->script_ptr(1)) {
            object->set_script_ptr(
                1, GOB_RunScript(object, &object->gob_scripts[1], static_cast<unsigned char *>(object->script_ptr(1))));
        }
        if (object->gob_work0 != 0) {
            int newVal = object->gob_work0 + object->gob_yVel;
            object->gob_yVel = newVal;
            if (newVal >= 0x10000) {
                object->gob_yVel = newVal - 0x10000;
                object->gob_currentFrameIndex = object->gob_currentFrameIndex + 1;
            }
        }
    }
    if (object->gob_f114 == -1) {
        object->gob_f110 = 0;
    }
    object->gob_f114 = -1;
}

// --- scripted_path_enemy_draw_section ---
extern "C" {

extern "C" void scripted_path_enemy_draw(int *object) {
    GOB_DisplayObject(reinterpret_cast<GXObject *>(object));
}
}

// --- scripted_path_enemy_init_section ---
extern "C" {
void scripted_path_enemy_init(GXObject *gob) {
    int scripted;
    scripted = 0;
    auto *scripts = gex::first_glob_script_set(gob->load_data());
    if (auto *first = gex::glob_script_target(scripts, 0)) {
        scripted = 1;
        gob->set_script_ptr(0, first);
        if (auto *second = gex::glob_script_target(scripts, 1))
            gob->set_script_ptr(1, second);
    }
    if (scripted)
        gob->gob_work0 = 0;
    else if (gob->gob_work0 == 0)
        gob->gob_work0 = 0x4000;
    EnemyInitPath(reinterpret_cast<GXObject *>(gob));
}
}
