#include "gex/game/globals.h"
#include "gex/game/object.h"
#include "gex/game/object_storage.h"
#include "gex/engine/native_lists.h"
#include "gex/engine/debug.h"
#include "gex/game/string_resources.h"

extern "C" void CLD_FreeAllRemovedCldObjectsFromList(ObjectList *list, int listIndex) {
    auto *node = static_cast<CollideObject *>(gex::list_pointer(list, 0));
    if (gex::list_pointer(node, 0) != nullptr) {
        CollideObject *next;
        do {
            next = static_cast<CollideObject *>(gex::list_pointer(node, 0));
            auto *type = static_cast<GXObject *>(gex::list_pointer(node, 2));
            if (type == 0) {
                LST_Remove(node);
                LST_AddTail(&gFreeCollisionObjects, node);
                gCollisionQueryCount = gCollisionQueryCount - 1;
            } else if ((type->gob_flags & 0x100000) != 0) {
                assert_fail(reinterpret_cast<const char *>(kStrObjectRuntimeObjectTypCollideMarkedRemoval),
                            type->gob_type);
            }
            node = next;
        } while (gex::list_pointer(next, 0) != nullptr);
    }
    if (gex::list_pointer(gex::list_pointer(&gFreeCollisionObjects, 2), 0) == node) {
        assert_fail(reinterpret_cast<const char *>(kStrObjectRuntimeProcessingCollisionsFreeList), listIndex);
    }
}
