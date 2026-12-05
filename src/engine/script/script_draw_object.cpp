#include "gex/engine/script_native.h"
#include "gex/game/object.h"

extern "C" {
void GOB_DisplayObjectScaleAndRotate(void *);

extern "C" unsigned char *SCRIPT_DrawObject(unsigned char *script, void *script_object) {
    GXObject *object = static_cast<GXObject *>(script_object);
    object->gob_flags2 |= UINT32_C(0x01000000);
    GOB_DisplayObjectScaleAndRotate(object);
    return script;
}
}
