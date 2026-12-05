#include "gex/engine/script_api.h"
#include "gex/engine/script_native.h"
#include "gex/game/object.h"
#include "gex/game/map_groups.h"
extern "C" {
unsigned char *SCRIPT_GetObjectLoadData(unsigned char *value, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    gScriptWorkLoadData = static_cast<Glob *>(object->load_data());
    gScriptWorkRegister = gScriptWorkLoadData ? 1u : 0u;
    return value;
}
}
