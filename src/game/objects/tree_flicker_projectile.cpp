#include "gex/game/gob.h"
#include "gex/game/object.h"
#include "gex/game/collision.h"
#include "gex/engine/spatial_sound.h"
#include "gex/game/collision_api.h"
#include "gex/game/object_api.h"
#include "gex/game/ui_api.h"
#include "gex/engine/script_api.h"

// --- tree_flicker_projectile_clid_section ---
extern "C" {

extern "C" void tree_flicker_projectile_clid(GXObject *object, CollisionEvent *hitInfo) {
    int collisionCheckResult;
    int32_t *pObj5d;
    GXObject *pObj5e;

    if (hitInfo->code == 0)
        return;
    collisionCheckResult = CLD_CheckAboveContour(object, hitInfo);
    if (collisionCheckResult != 0)
        return;
    pObj5d = object->hit_other_box();
    if ((pObj5d[0] & 0xffff) == 2 || (pObj5d[0] & 0xffff) == 0) {
        pObj5e = object->hit_object();
        if ((pObj5e->gob_flags & 0x400000) != 0) {
            snd_play_object_sound_default(reinterpret_cast<void **>(pObj5e), 0x80);
            AddVisualScoreFromTable(reinterpret_cast<void **>(pObj5e), 0, 0);
            object_94_install_flickering_overlay_for_tree(pObj5e);
        }
    }
    GOB_RemoveObject(object);
}
}

// --- tree_flicker_projectile_do_it_section ---
extern "C" {

unsigned int collision_probe_object_motion_for_tile_hit(GXObject *);

void tree_flicker_projectile_do_it(GXObject *object) {
    GXObject *effect;
    object->gob_xold = object->gob_xpos;
    object->gob_yold = object->gob_ypos;
    object->gob_oldFlags = object->gob_flags;
    object->gob_oldGroup = object->gob_currentFrameGroup;
    object->gob_oldIndex = object->gob_currentFrameIndex;
    object->gob_leftEdge = 0;
    object->gob_rightEdge = 0;
    object->gob_topEdge = 0;
    object->gob_bottomEdge = 0;
    object->gob_flags2 = (object->gob_flags2 & ~0x200u) | ((object->gob_flags2 & 0x100u) << 1);
    object->gob_flags2 &= ~0x100u;
    if (OBI_CheckRemoveObject(reinterpret_cast<GXObject *>(object)) == 0) {
        GOB_PhysicsStepX(object);
        GOB_PhysicsStepY(object);
        if (collision_probe_object_motion_for_tile_hit(object) != 0) {
            effect = GOB_AddObject(0x5c, object->gob_xpos, object->gob_ypos, gScriptCurrentGlob);
            if (effect != 0) {
                effect->gob_currentFrameGroup = 0x1e;
                effect->gob_flashTime = 6;
                effect->gob_work2 = 0x320000;
                effect->gob_state = 0x41;
                effect->gob_xScale = 0x8000;
                effect->gob_yScale = 0x8000;
                effect->gob_angle = 0x10000;
                effect->gob_rect = 0x1f801f00;
                GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(effect),
                                             reinterpret_cast<GXObject *>(object));
            }
            GOB_RemoveObject(object);
        }
        object->gob_work0 += 1;
        if (object->gob_work0 >= 2) {
            object->gob_work0 = 0;
            object->gob_currentFrameIndex += 1;
        }
    }
    if (object->gob_f114 == -1)
        object->gob_f110 = 0;
    object->gob_f114 = -1;
}
}

// --- tree_flicker_projectile_draw_section ---
extern "C" {
extern "C" void tree_flicker_projectile_draw(void *object) {
    GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(object));
}
}

// --- tree_flicker_projectile_init_section ---
extern "C" void tree_flicker_projectile_init(GXObject *object) {
    object->gob_currentFrameGroup = 0x1D;
    object->gob_removeRadius = 0x00200000;
    object->gob_oldContourDist = static_cast<int32_t>(0xFFF60000u);
    object->gob_work2 = 2;
}
