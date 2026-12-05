#include "gex/engine/script_api.h"
#include "gex/engine/script_native.h"
#include "gex/game/object.h"

extern "C" {

extern "C" unsigned char *SCRIPT_SetFrameGroup(unsigned char *cursor, void *script_object) {
    GXObject *object = static_cast<GXObject *>(script_object);
    object->gob_currentFrameGroup = static_cast<int32_t>(gScriptWorkRegister);
    return cursor;
}
}
