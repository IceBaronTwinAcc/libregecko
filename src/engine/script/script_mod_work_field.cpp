#include "gex/engine/script_api.h"
#include "gex/engine/script_native.h"
#include "gex/engine/fixed_arithmetic.h"
#include "gex/game/object.h"

extern "C" {

extern "C" unsigned char *SCRIPT_ModWorkField(unsigned char *script, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    const auto divisor = gex::signed_word_value(static_cast<uint32_t>(*object->scalar_field_ptr(*script)));
    const auto dividend = gex::signed_word_value(gScriptWorkRegister);
    if (!divisor || (dividend == INT32_MIN && divisor == -1)) {
        static char error[] = "invalid script field remainder";
        SCRIPT_ExitScriptError(error);
    }
    gScriptWorkRegister = static_cast<uint32_t>(dividend % divisor);
    return script + 1;
}
}
