#include "gex/game/gob.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/game/collision.h"
#include "gex/game/collision_api.h"
#include "gex/game/object_api.h"

// --- impact_projectile_clid_section ---
extern "C" {
extern "C" void object_369_noop_hook(GXObject *);

extern "C" void impact_projectile_clid(GXObject *object, CollisionEvent *collisionData) {
    int isAboveContour;
    unsigned int collisionType;

    if (collisionData->code != 0) {
        isAboveContour = CLD_CheckAboveContour(object, collisionData);
        if (isAboveContour == 0) {
            collisionType = static_cast<uint32_t>(*object->hit_other_box()) & 0xffff;
            if (collisionType != 5) {
                if (collisionType == 2 || collisionType == 0) {
                    object->hit_object()->gob_flags2 |= 0x8000;
                    object_369_noop_hook(object);
                }
                GOB_RemoveObject(object);
            }
        }
    }
}
}

// --- impact_projectile_do_it_section ---
extern "C" {

unsigned int collision_probe_object_motion_for_tile_hit(GXObject *);
void object_369_noop_hook(GXObject *);

void impact_projectile_do_it(GXObject *object) {
    object->gob_xold = object->gob_xpos;
    object->gob_yold = object->gob_ypos;
    object->gob_oldFlags = object->gob_flags;
    object->gob_oldGroup = object->gob_currentFrameGroup;
    object->gob_oldIndex = object->gob_currentFrameIndex;
    object->gob_leftEdge = 0;
    uint32_t flags = object->gob_flags2;
    object->gob_rightEdge = 0;
    object->gob_topEdge = 0;
    object->gob_bottomEdge = 0;
    flags = ((((int32_t)flags * 2 ^ flags) & 0x200) ^ flags);
    object->gob_flags2 = flags;
    object->gob_flags2 = (flags & 0xfffffeff);
    int removeCheck = OBI_CheckRemoveObject(reinterpret_cast<GXObject *>(object));
    if (removeCheck == 0) {
        GOB_PhysicsStepX(object);
        GOB_PhysicsStepY(object);
        unsigned int collisionHit = collision_probe_object_motion_for_tile_hit(object);
        if (collisionHit != 0) {
            object_369_noop_hook(object);
            GOB_RemoveObject(object);
        }
        flags = static_cast<int32_t>(object->gob_work0) + 1;
        object->gob_work0 = flags;
        if (static_cast<int32_t>(flags) >= 2) {
            object->gob_work0 = 0;
            object->gob_currentFrameIndex = object->gob_currentFrameIndex + 1;
        }
        object->gob_work1 = object->gob_work1 - 1;
    }
    if (object->gob_f114 == -1)
        object->gob_f110 = 0;
    object->gob_f114 = -1;
}
}

// --- impact_projectile_draw_section ---
extern "C" {
extern void __nop(void);

void impact_projectile_draw(GXObject *gob) {
    int xpos = gob->gob_xpos;
    int ypos = gob->gob_ypos;
    int xScale = gob->gob_xScale;
    int yScale = gob->gob_yScale;
    GOB_RezzifyObject(reinterpret_cast<GXObject *>(gob));
    object_apply_depth_scale_and_draw_offset(gob);
    GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(gob));
    gob->gob_xpos = xpos;
    gob->gob_ypos = ypos;
    gob->gob_xScale = xScale;
    gob->gob_yScale = yScale;
}
}

// --- impact_projectile_init_section ---
extern "C" {

extern "C" void impact_projectile_init(GXObject *object) {
    object->gob_currentFrameGroup = 0x1a;
    int randomValue = UTL_ReallyRandom(5);
    object->gob_work2 = 2;
    object->gob_removeRadius = 0x30000000;
    object->gob_work1 = randomValue + 1;
}
}
