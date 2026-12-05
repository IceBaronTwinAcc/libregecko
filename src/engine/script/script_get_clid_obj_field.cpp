#include "gex/engine/script_api.h"
#include "gex/engine/script_native.h"
#include "gex/game/object.h"
extern "C" {
extern "C" unsigned char *SCRIPT_GetCLIDObjField(unsigned char *script, void *script_object) {
    GXObject *object = static_cast<GXObject *>(script_object);
    unsigned int fieldIndex = script[0];
    GXObject *hit = object->hit_object();
    gScriptWorkRegister = hit ? static_cast<unsigned int>(*hit->scalar_field_ptr(static_cast<int>(fieldIndex))) : 0u;
    return script + 1;
}
}
