#include "gex/game/object_storage.h"
#include "gex/engine/archive_api.h"
#include "gex/engine/native_lists.h"
extern "C" {
void CLD_InitCollides(void) {
    ObjectList *entry;
    int n;
    ObjectList *list;
    LST_Init(&gFreeCollisionObjects);
    LST_Init(&gCollisionObjects);
    entry = static_cast<ObjectList *>(MEM_AllocMem(100 * static_cast<int>(sizeof(ObjectList))));
    n = 100;
    do {
        LST_AddTail(&gFreeCollisionObjects, entry);
        entry++;
    } while (--n);
    for (list = gCollisionObjectsByType; list <= &gCollisionObjectsByType[11]; list++)
        LST_Init(list);
}
}
