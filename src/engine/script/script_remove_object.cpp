#include "gex/engine/globals.h"
#include "gex/engine/debug.h"
#include "gex/engine/script_native.h"
#include "gex/game/object.h"
#include "gex/game/object_api.h"

extern "C" const char kStrScriptRemoveREMOVINGOBJECT[];

extern "C" unsigned char *SCRIPT_RemoveObject(unsigned char *script, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    GXObject *previousSibling;
    GXObject *parentOrChild;

    parentOrChild = object->parent();
    if (parentOrChild != 0) {
        previousSibling = parentOrChild->child();
        if (object == previousSibling) {
            parentOrChild->set_child(object->sibling());
        } else {
            parentOrChild = previousSibling->sibling();
            while (parentOrChild != object) {
                previousSibling = previousSibling->sibling();
                parentOrChild = previousSibling->sibling();
            }
            previousSibling->set_sibling(object->sibling());
        }
        object->set_parent(nullptr);
        object->set_sibling(nullptr);
    }
    parentOrChild = object->child();
    if (parentOrChild != 0) {
        do {
            parentOrChild->set_parent(nullptr);
            parentOrChild = parentOrChild->sibling();
        } while (parentOrChild != 0);
        object->set_child(nullptr);
    }
    GOB_Remove(object);
    if (gDebugVar > 1) {
        TracePrintf_Debug(kStrScriptRemoveREMOVINGOBJECT);
    }
    return script;
}
