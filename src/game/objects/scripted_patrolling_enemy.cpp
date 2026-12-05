#include "gex/game/object.h"
#include <cstdint>
#include "gex/engine/glob_runtime.h"
#include "gex/engine/glob_scripts.h"
#include "gex/game/gob.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"

// --- scripted_patrolling_enemy_clid_section ---

extern "C" {

extern "C" void scripted_patrolling_enemy_clid(GXObject *object, int *collisionData) {
    unsigned int otherHitBoxType;
    unsigned int objectHitBoxType;

    if (*collisionData != 0) {
        objectHitBoxType = *object->hit_box() & 0xffff;
        otherHitBoxType = *object->hit_other_box() & 0xffff;
        if (object->hit_object() == gPlayerObject &&
            ((objectHitBoxType == 1 || objectHitBoxType == 7 ||
              ((objectHitBoxType == 0 || objectHitBoxType == 8) && (otherHitBoxType == 0 || otherHitBoxType == 8))))) {
            PlayerDamage();
        }
    }
}
}

// --- scripted_patrolling_enemy_do_it_section ---
extern "C" unsigned char *GOB_RunScript(GXObject *, EncounterScript *, unsigned char *);
extern "C" void scripted_patrolling_enemy_do_it(GXObject *gOb) {
    gOb->gob_xold = gOb->gob_xpos;
    gOb->gob_yold = gOb->gob_ypos;
    gOb->gob_oldFlags = gOb->gob_flags;
    gOb->gob_oldGroup = gOb->gob_currentFrameGroup;
    gOb->gob_oldIndex = gOb->gob_currentFrameIndex;
    gOb->gob_leftEdge = 0;
    gOb->gob_rightEdge = 0;
    gOb->gob_topEdge = 0;
    gOb->gob_bottomEdge = 0;
    gOb->gob_flags2 ^= ((gOb->gob_flags2 * 2 ^ gOb->gob_flags2) & 0x200);
    gOb->gob_flags2 &= 0xfffffeff;
    int removalStatus = OBI_CheckRemoveObject(reinterpret_cast<GXObject *>(gOb));
    if (removalStatus == 0) {
        if (gOb->script_ptr(0))
            gOb->set_script_ptr(
                0, GOB_RunScript(gOb, &gOb->gob_scripts[0], static_cast<unsigned char *>(gOb->script_ptr(0))));
        if (gOb->script_ptr(1))
            gOb->set_script_ptr(
                1, GOB_RunScript(gOb, &gOb->gob_scripts[1], static_cast<unsigned char *>(gOb->script_ptr(1))));
        if (gOb->gob_work0 != 0) {
            int32_t yVelocity = gOb->gob_yVel + gOb->gob_work0;
            gOb->gob_yVel = yVelocity;
            if (yVelocity >= 0x10000) {
                gOb->gob_yVel = yVelocity - 0x10000;
                gOb->gob_currentFrameIndex = gOb->gob_currentFrameIndex + 1;
            }
        }
        object_advance_motion_path(reinterpret_cast<GXObject *>(gOb));
    }
    if (gOb->gob_f114 == -1)
        gOb->gob_f110 = 0;
    gOb->gob_f114 = -1;
}

// --- scripted_patrolling_enemy_draw_section ---
extern "C" {
extern "C" void scripted_patrolling_enemy_draw(void *objectData) {
    GOB_DisplayObject(reinterpret_cast<GXObject *>(objectData));
}
}

// --- scripted_patrolling_enemy_init_section ---
extern "C" {
GXObFrame *GOB_GetCurrentFrameWithDefault(GXObject *);

void scripted_patrolling_enemy_init(GXObject *object) {
    int hasLinkedObjects = 0;

    const int32_t *frame = reinterpret_cast<const int32_t *>(GOB_GetCurrentFrameWithDefault(object));
    if (frame != nullptr && (frame[0] & 1) != 0) {
        object->gob_work3 = frame[7];
    }
    auto *scripts = gex::first_glob_script_set(object->load_data());
    if (auto *first = gex::glob_script_target(scripts, 0)) {
        hasLinkedObjects = 1;
        object->set_script_ptr(0, first);
        if (auto *second = gex::glob_script_target(scripts, 1))
            object->set_script_ptr(1, second);
    }
    if (hasLinkedObjects) {
        object->gob_work0 = 0;
    } else if (object->gob_work0 == 0) {
        object->gob_work0 = 0x4000;
    }
    EnemyInitPath(reinterpret_cast<GXObject *>(object));
}
}
