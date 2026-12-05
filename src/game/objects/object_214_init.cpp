#include "gex/game/globals.h"
#include "gex/game/object.h"
#include "gex/game/object_api.h"
extern "C" {
void object_214_init(GXObject *object, void *ignored) {
    (void)ignored;
    GOB_SetObjectDisplayPriority(object, 9);
    gObject214ActiveInstance = object;
}
}
