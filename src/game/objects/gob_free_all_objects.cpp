#include "gex/game/object.h"
#include "gex/engine/native_lists.h"
#include "gex/engine/debug.h"
#include "gex/game/globals.h"
#include "gex/game/object_api.h"

extern "C" {
extern const char kStrObjectGobFreeERRORFREEINGALLOBJECTSL[];

void CLD_RemoveAllCollisionObjects(void);
}

extern "C" void GOB_FreeAllObjects(void) {
    for (auto &objectList : gLevelObjectLists) {
        while (auto *gob = static_cast<GXObject *>(LST_RemTail(&objectList))) {
            if ((gob->gob_flags & 0x100000) == 0) {
                GOB_RemoveMapObject(reinterpret_cast<GXObject *>(gob));
            }
            LST_AddTail(&free_object_list_head, gob);
            live_object_count--;
        }
    }

    if (live_object_count != 0) {
        assert_fail(reinterpret_cast<const char *>(kStrObjectGobFreeERRORFREEINGALLOBJECTSL));
    }

    live_object_count = 0;
    CLD_RemoveAllCollisionObjects();
}
