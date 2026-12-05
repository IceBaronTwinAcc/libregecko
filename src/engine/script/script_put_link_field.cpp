#include "gex/engine/script_api.h"
#include "gex/engine/script_native.h"
#include "gex/game/object.h"

extern "C" unsigned char *SCRIPT_PutLinkField(unsigned char *script, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    int linkIndex = *script++;
    int fieldIndex = *script++;
    GXObject *linked = object->field_ptr<GXObject>(linkIndex);
    *linked->scalar_field_ptr(fieldIndex) = static_cast<int32_t>(gScriptWorkRegister);
    return script;
}