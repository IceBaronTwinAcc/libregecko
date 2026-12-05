#include "gex/engine/globals.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/game/string_resources.h"

// --- event_45left ---
extern "C" {

extern "C" char kStrObjectRuntimeEvent45Left[];

extern "C" int script_event_hit_45_left(GXObject *object) {
    if ((object->gob_flags & 0x1f000000) == 0x0d000000) {
        if (gDebugVar > 1) {
            TracePrintf_Debug(kStrObjectRuntimeObjectType, object->gob_type);
            TracePrintf_Debug(kStrObjectRuntimeEvent45Left);
        }
        return 1;
    }
    return 0;
}
}

// --- event_end_path ---
extern "C" {

extern char kStrObjectRuntimeEventEndPath[];

extern "C" int script_event_end_path(GXObject *object) {
    if ((object->gob_flags2 & 0x20) != 0) {
        if (gDebugVar > 1) {
            TracePrintf_Debug(kStrObjectRuntimeObjectType, object->gob_type);
            TracePrintf_Debug(kStrObjectRuntimeEventEndPath);
        }
        object->gob_flags2 &= 0xffffffdfu;
        return 1;
    }
    return 0;
}
}

// --- event_extract_u_short ---
// VC4 orders commutative operands/registers by internal symbol numbering,

extern "C" {
unsigned int EVENT_ExtractUShort(unsigned char **cursor) {
    unsigned int value = ((*cursor)[1] << 8) | (*cursor)[0];
    *cursor += 2;
    return value;
}
}

// --- event_gxhit ---
extern "C" {
extern "C" int script_event_gx_hit() {
    return 0;
}
}

// --- event_hit_ceiling ---
extern "C" {

extern char kStrObjectRuntimeEventHitCeiling[];

extern "C" int script_event_hit_ceiling(GXObject *object) {
    if ((object->gob_flags & 0x1f000000) == 0x1f000000) {
        if (gDebugVar > 1) {
            TracePrintf_Debug(kStrObjectRuntimeObjectType, object->gob_type);
            TracePrintf_Debug(kStrObjectRuntimeEventHitCeiling);
        }
        return 1;
    }
    return 0;
}
}

// --- event_hit_monster ---
extern "C" {
extern "C" int event_hitMonster() {
    return 0;
}
}

// --- event_hit_plat ---
extern "C" {
extern "C" int event_hitPlat() {
    return 0;
}
}

// --- event_hitgx ---
extern "C" {
extern "C" int script_event_hit_gx() {
    return 0;
}
}
