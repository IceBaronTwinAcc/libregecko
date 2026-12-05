#include "gex/engine/script_api.h"
#include "gex/engine/script_native.h"

unsigned char *gex::call_script_native(unsigned index, unsigned char *cursor, void *object) {
    if (index >= script_native_count || !gScriptNativeFunctionTable[index]) {
        static char error[] = "invalid native script callback";
        SCRIPT_ExitScriptError(error);
    }
    return gScriptNativeFunctionTable[index](cursor, object);
}
