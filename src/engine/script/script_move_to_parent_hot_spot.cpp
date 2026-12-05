#include "gex/engine/script_api.h"
#include "gex/engine/script_native.h"
#include "gex/game/object.h"
extern "C" {

int GOB_GetHotSpot(GXObject *gob, int group, int index, int *x, int *y);
extern "C" unsigned char *SCRIPT_MoveToParentHotSpot(unsigned char *script, void *script_object) {
    auto *gob = static_cast<GXObject *>(script_object);
    int x;
    int y;
    int group;
    int index;
    group = *script++;
    index = *script++;
    if (gob->parent()) {
        if (GOB_GetHotSpot(gob->parent(), group, index, &x, &y)) {
            gob->gob_xpos = x;
            gob->gob_ypos = y;
        }
    } else if (GOB_GetHotSpot(static_cast<GXObject *>(gScriptObjectToPlaceBehind), group, index, &x, &y)) {
        gob->gob_xpos += x;
        gob->gob_ypos += y;
    }
    return script;
}
}
