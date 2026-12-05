#include "gex/engine/script_api.h"
#include "gex/engine/script_native.h"
extern "C" {
struct GXObject_Boss;
extern "C" int kf_boss_state(GXObject_Boss *);

extern "C" unsigned char *SCRIPT_TurtleHeadAttack(unsigned char *value, void *script_object) {
    auto *object = static_cast<void **>(script_object);
    int result = kf_boss_state(reinterpret_cast<GXObject_Boss *>(object));
    auto *ecx_dummy = value;
    gScriptWorkRegister = result;
    return ecx_dummy;
}
}
