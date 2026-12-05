#include "gex/game/object.h"
#include "gex/game/collision_api.h"
#include "gex/game/object_api.h"

// --- enemy_clid ---
extern "C" {
extern "C" void EnemyClid(GXObject *object, unsigned int *hitData) {
    DefHit(object, reinterpret_cast<int *>(hitData));
    CLID_GenericPlat(object, reinterpret_cast<CollisionEvent *>(hitData));
}
}

// --- enemy_do_it ---
extern "C" void EnemyDoIt(GXObject *object) {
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
    object->gob_flags2 &= 0xfffffeff;
    object_advance_motion_path(reinterpret_cast<GXObject *>(object));
    GOB_ProcessEvents(reinterpret_cast<GXObject *>(object));
    if (object->gob_f114 == -1) {
        object->gob_f110 = 0;
    }
    object->gob_f114 = -1;
}

// --- enemy_init ---
extern "C" {
extern "C" void EnemyInit(GXObject *object, int p2) {
    DefInit(object, p2);
    EnemyInitPath(object);
}
}
