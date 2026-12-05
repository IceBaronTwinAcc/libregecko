#include "gex/engine/script_api.h"
#include "gex/game/object.h"
extern "C" {

extern "C" unsigned char *SCRIPT_SubFields(unsigned char *script, void *script_object) {
    auto *gob = static_cast<GXObject *>(script_object);
    int minuendFieldIndex = *script++;
    int subtrahendFieldIndex = *script++;
    gScriptWorkRegister = *gob->scalar_field_ptr(minuendFieldIndex) - *gob->scalar_field_ptr(subtrahendFieldIndex);
    return script;
}
}
