#include "gex/engine/script_api.h"
#include "gex/engine/script_native.h"
#include "gex/game/object.h"
#include "gex/game/player_api.h"
extern "C" {

extern "C" unsigned char *SCRIPT_TrackGXPositionY(unsigned char *script, void *script_object) {
    auto *obj = static_cast<GXObject *>(script_object);
    GXObject *ancestor = obj->parent();
    int32_t yValue;
    if (!ancestor) {
        yValue = obj->gob_ypos;
    } else {
        while (ancestor->parent()) {
            ancestor = ancestor->parent();
        }
        yValue = ancestor->gob_ypos;
    }
    gScriptWorkRegister = gPlayerObject->gob_ypos - yValue;
    return script;
}
}
