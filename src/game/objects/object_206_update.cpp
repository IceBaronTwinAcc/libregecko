#include "gex/game/gob.h"
extern "C" {
void CameraBarrierAdjustCamera(GXObject *, int, int);
unsigned object_206_update(unsigned *object) {
    unsigned result = OBI_CheckRemoveObject(reinterpret_cast<GXObject *>(object));
    if (result == 0)
        CameraBarrierAdjustCamera(reinterpret_cast<GXObject *>(object), 0x500000, 0);
    return result;
}
}
