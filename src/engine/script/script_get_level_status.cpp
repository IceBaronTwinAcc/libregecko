#include "gex/engine/script_api.h"
#include "gex/engine/script_native.h"
#include "gex/game/globals.h"

typedef unsigned char byte;
typedef unsigned int uint;
extern "C" {
extern "C" unsigned char *SCRIPT_GetLevelStatus(unsigned char *script, void *script_object) {
    if (*script >= sizeof(gLevelRemoteCollectionFlags)) {
        static char error[] = "invalid script level status index";
        SCRIPT_ExitScriptError(error);
    }
    gScriptWorkRegister = gLevelRemoteCollectionFlags[*script];
    return script + 1;
}
}
