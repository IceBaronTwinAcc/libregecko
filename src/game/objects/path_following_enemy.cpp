#include "gex/game/object.h"
#include "gex/game/collision_api.h"
#include "gex/game/gob.h"
#include "gex/game/object_api.h"
#include "gex/engine/glob_runtime.h"

// --- path_following_enemy_clid_section ---
// This collision callback forwards both arguments without accessing their layout.
extern "C" {
void path_following_enemy_clid(void *object, unsigned int *collision) {
    CLID_GenericPlat(reinterpret_cast<GXObject *>(object), reinterpret_cast<CollisionEvent *>(collision));
}
}

// --- path_following_enemy_do_it_section ---

extern "C" void path_following_enemy_do_it(GXObject *object) {
    object->gob_xold = object->gob_xpos;
    object->gob_yold = object->gob_ypos;
    object->gob_oldFlags = object->gob_flags;
    object->gob_oldGroup = object->gob_currentFrameGroup;
    object->gob_oldIndex = object->gob_currentFrameIndex;
    object->gob_leftEdge = 0;
    object->gob_rightEdge = 0;
    object->gob_topEdge = 0;
    object->gob_bottomEdge = 0;
    object->gob_flags2 = (((object->gob_flags2 * 2 ^ object->gob_flags2) & 0x200) ^ object->gob_flags2);
    object->gob_flags2 &= 0xfffffeffu;

    if (OBI_CheckRemoveObject(reinterpret_cast<GXObject *>(object)) == 0) {
        if (object->gob_work3 != 0)
            object_advance_motion_path(reinterpret_cast<GXObject *>(object));
        if (object->gob_work0 != 0) {
            int value = object->gob_work0 + object->gob_yVel;
            object->gob_yVel = value;
            if (value >= 0x10000) {
                object->gob_yVel = value - 0x10000;
                object->gob_currentFrameIndex = object->gob_currentFrameIndex + 1;
            }
        }
    }
    if (object->gob_f114 == -1)
        object->gob_f110 = 0;
    object->gob_f114 = -1;
}

// --- path_following_enemy_draw_section ---
extern "C" {
extern "C" void path_following_enemy_draw(void *object) {
    GOB_DisplayObject(reinterpret_cast<GXObject *>(object));
}
}

// --- path_following_enemy_init_section ---
extern "C" {
void path_following_enemy_init(GXObject *object) {
    auto *glob = static_cast<Glob *>(object->load_data());
    GXObFrame *frame = nullptr;
    if (glob && glob->group_count > 0 && glob->gxlob_anims && glob->gxlob_anims[0])
        frame = glob->gxlob_anims[0][0];
    if (frame && (frame->flags & 1u) != 0)
        object->set_path_start(frame->hotspot_a);
    if (object->gob_work0 == 0)
        object->gob_work0 = 0x4000;
    EnemyInitPath(reinterpret_cast<GXObject *>(object));
}
}
