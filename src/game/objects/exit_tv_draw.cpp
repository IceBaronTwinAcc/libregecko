#include "gex/game/object.h"
#include "gex/game/globals.h"
#include "gex/game/object_api.h"
extern "C" {

extern "C" void ExitTVDraw(GXObject *object) {
    if (object->gob_work1 == (int)0x80000000) {
        object->gob_xScale = gLevelExitTelevisionWidth;
        object->gob_yScale = gLevelExitTelevisionHeight;
        object->gob_angle = object->gob_angle + 0x100;
        GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(object));
        return;
    }
    DefDraw(object);
}
}
