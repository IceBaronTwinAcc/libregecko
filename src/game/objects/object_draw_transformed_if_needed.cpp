#include "gex/game/gob.h"
#include "gex/game/object.h"
#include "gex/game/object_api.h"
extern "C" {

extern "C" void object_draw_transformed_if_needed(GXObject *object) {
    if (object->gob_flags2 & 0x40) {
        GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(object));
        return;
    }
    if (object->gob_angle != 0) {
        GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(object));
        return;
    }
    GOB_DisplayObject(reinterpret_cast<GXObject *>(object));
}
}
