#include "gex/engine/globals.h"
#include "gex/game/object.h"
#include "gex/engine/script_native.h"
#include "gex/engine/debug.h"
#include "gex/game/string_resources.h"

// --- event_ledgeright ---
extern "C" {

extern char kStrObjectRuntimeEventLedgeright[];
}

extern "C" int script_event_ledge_right(GXObject *object) {
    if ((object->gob_flags & 0x1f000000) == 0x6000000) {
        if (gDebugVar > 1) {
            TracePrintf_Debug(kStrObjectRuntimeObjectType, object->gob_type);
            TracePrintf_Debug(kStrObjectRuntimeEventLedgeright);
        }
        return 1;
    }
    return 0;
}

// --- event_removed ---
extern "C" {
extern "C" int script_event_removed() {
    return 0;
}
}

// --- event_unimplemented ---
extern "C" {

extern "C" {
extern const char kScriptEventLedgeObjectAssertionText[];
}

extern "C" unsigned char *EVENT_Unimplemented(unsigned char *value, void *script_object) {
    assert_fail(kScriptEventLedgeObjectAssertionText);
    return value;
}
}

// --- event_whacked ---
extern "C" {
extern "C" int script_event_whacked() {
    return 0;
}
}
