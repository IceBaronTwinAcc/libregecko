#include "gex/engine/script_api.h"
#include "gex/engine/script_native.h"
#include "gex/game/object_api.h"
extern "C" {

extern "C" unsigned char *SCRIPT_CollectAnItem(unsigned char *script, void *script_object) {
    CollectAnItem(gScriptWorkRegister);
    return script;
}
}
