#include "gex/engine/script_api.h"
#include "gex/engine/script_native.h"
#include "gex/game/object.h"
typedef unsigned char byte;
extern "C" {
extern "C" unsigned char *SCRIPT_SubWorkField(unsigned char *script, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    gScriptWorkRegister -= static_cast<uint32_t>(*object->scalar_field_ptr(*script));
    return script + 1;
}
}
