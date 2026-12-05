#include "gex/engine/globals.h"
#include "gex/game/object.h"

extern "C" {

void GOB_RemoveMapObject(void *);
int OBI_CheckRemoveObject(GXObject *object) {
    int distance = object->gob_removeRadius;
    if ((object->gob_flags & 0x100000) != 0)
        return 1;
    int x = object->gob_xpos;
    if (gCameraXPosition - distance > x || gCameraXPosition + distance + 0x1400000 < x ||
        gCameraYPosition - distance > object->gob_ypos || gCameraYPosition + distance + 0xf00000 < object->gob_ypos) {
        GOB_RemoveMapObject(object);
        return 1;
    }
    return 0;
}
}
