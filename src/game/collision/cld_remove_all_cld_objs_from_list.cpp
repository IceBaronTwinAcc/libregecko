#include "gex/game/globals.h"
#include "gex/engine/native_lists.h"
#include "gex/game/object_storage.h"
extern "C" {

extern "C" void cld_move_list_objects_to_free_pool(void **listHead) {
    void *collisionNode;
    while (collisionNode = LST_RemTail(listHead), collisionNode) {
        LST_AddTail((void **)&gFreeCollisionObjects, collisionNode);
        gCollisionQueryCount--;
    }
}
}
