#include "gex/engine/script_api.h"
#include "gex/engine/script_native.h"
#include "gex/game/object.h"
#include "gex/game/player_api.h"

extern "C" unsigned char *SCRIPT_TrackGXPositionX(unsigned char *script, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    int ancestor;

    GXObject *parent = object->parent();
    if (parent == nullptr) {
        ancestor = object->gob_xpos;
    } else {
        GXObject *root = parent;
        while (root->parent() != nullptr)
            root = root->parent();
        ancestor = root->gob_xpos;
    }
    gScriptWorkRegister = gPlayerObject->gob_xpos - ancestor;
    return script;
}
