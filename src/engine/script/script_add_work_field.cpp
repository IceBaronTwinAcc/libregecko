#include "gex/engine/script_api.h"
#include "gex/engine/script_native.h"
#include "gex/game/object.h"
extern "C" {
extern "C" unsigned char *SCRIPT_AddWorkField(unsigned char *script, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    unsigned fieldIndex = *script++;
    uint32_t result = gScriptWorkRegister;
    result += static_cast<uint32_t>(*object->scalar_field_ptr(static_cast<int>(fieldIndex)));
    gScriptWorkRegister = result;
    return script;
}
}
