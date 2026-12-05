#include "gex/game/globals.h"
#include "gex/game/object.h"
#include "gex/engine/native_lists.h"
#include "gex/engine/debug.h"
#include "gex/game/string_resources.h"
extern "C" {

extern char kStrObjectRuntimeObjectMOVEListTypCollide[];

void CLD_ResetCollides(void);
void CLD_CallAllCollisions(void);
void CLD_CollideWithRest(int type, CollideObject *collisionNode);
void CLD_ProcessCollisions(void) {
    CollideObject *collisionNode;
    CollideObject *nextNode;
    int i;
    CollideObject *currentNode;
    CLD_ResetCollides();
    gCollisionNormalCheckState = 0;
    gCollisionCandidatePairCount = 0;
    gCollisionAngleCheckState = 0;
    gCollisionProcessState = 0;
    while ((collisionNode = static_cast<CollideObject *>(LST_RemTail(&gCollisionObjects))) != 0) {
        if (!gex::list_pointer(collisionNode, 2)) {
            LST_Remove(collisionNode);
            LST_AddTail(&gFreeCollisionObjects, collisionNode);
            gCollisionQueryCount--;
        } else {
            if (static_cast<GXObject *>(gex::list_pointer(collisionNode, 2))->gob_flags & 0x100000)
                assert_fail(kStrObjectRuntimeObjectMOVEListTypCollide,
                            static_cast<GXObject *>(gex::list_pointer(collisionNode, 2))->gob_type);
            LST_AddTail(&gCollisionObjectsByType
                            [(static_cast<GXObject *>(gex::list_pointer(collisionNode, 2))->gob_flags & 0xf00) >> 8],
                        collisionNode);
        }
    }
    for (i = 0; i <= 11; i++) {
        currentNode = static_cast<CollideObject *>(gex::list_pointer(&gCollisionObjectsByType[i], 0));
        while (gex::list_pointer(currentNode, 0)) {
            nextNode = static_cast<CollideObject *>(gex::list_pointer(currentNode, 0));
            if (!gex::list_pointer(currentNode, 2)) {
                LST_Remove(currentNode);
                LST_AddTail(&gFreeCollisionObjects, currentNode);
                gCollisionQueryCount--;
            } else {
                if (static_cast<GXObject *>(gex::list_pointer(currentNode, 2))->gob_flags & 0x100000)
                    assert_fail(kStrObjectRuntimeObjectTypCollideMarkedRemoval,
                                static_cast<GXObject *>(gex::list_pointer(currentNode, 2))->gob_type);
                CLD_CollideWithRest(i, currentNode);
            }
            currentNode = nextNode;
        }
        if (gex::list_pointer(gex::list_pointer(&gFreeCollisionObjects, 2), 0) == currentNode)
            assert_fail(reinterpret_cast<const char *>(kStrObjectRuntimeProcessingCollisionsFreeList), i);
    }
    CLD_CallAllCollisions();
}
}