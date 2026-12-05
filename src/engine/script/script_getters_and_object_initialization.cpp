#include "gex/engine/level_api.h"
#include "gex/engine/script_api.h"
#include "gex/engine/script_native.h"
#include "gex/game/object.h"
#include "gex/game/map_groups.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"
#include "gex/engine/globals.h"

// --- script_get_clid_obj_type ---

extern "C" unsigned char *SCRIPT_GetCLIDObjType(unsigned char *script, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    GXObject *obj = object->hit_object();
    if (obj != 0) {
        gScriptWorkRegister = obj->gob_type;
        return script;
    }
    gScriptWorkRegister = -1;
    return script;
}

// --- script_get_field_from_parent ---
extern "C" {

extern "C" unsigned char *SCRIPT_GetFieldFromParent(unsigned char *script, void *script_object) {
    auto *gob = static_cast<GXObject *>(script_object);
    int field = *script++;
    GXObject *source = gob->parent();
    if (!source)
        source = static_cast<GXObject *>(gScriptObjectToPlaceBehind);
    if (!source) {
        gScriptWorkRegister = -1;
        return script;
    }
    gScriptWorkRegister = *source->scalar_field_ptr(field);
    return script;
}
}

// --- script_get_global_array_value ---

typedef unsigned int uint;
extern "C" {

extern "C" unsigned char *SCRIPT_GetGlobalArrayValue(unsigned char *scriptCursor, void *script_object) {
    uint arrayIndex;

    arrayIndex = EVENT_ExtractUShort(&scriptCursor);
    gScriptWorkRegister = static_cast<int *>(gObjectScriptVariablePointers[arrayIndex])[gScriptWorkRegister];
    return scriptCursor;
}
}

// --- script_get_parent_group ---

extern "C" unsigned char *SCRIPT_GetParentGroup(unsigned char *script, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    GXObject *parentObject = object->parent();
    if (parentObject != 0) {
        gScriptWorkRegister = parentObject->gob_currentFrameGroup;
        return script;
    }
    gScriptWorkRegister = -1;
    return script;
}

// --- script_get_parent_index ---

extern "C" unsigned char *SCRIPT_GetParentIndex(unsigned char *script, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    if (object->parent() != 0)
        gScriptWorkRegister = object->parent()->gob_currentFrameIndex;
    else
        gScriptWorkRegister = -1;
    return script;
}

// --- script_get_remote_status ---
extern "C" {

extern "C" unsigned char *SCRIPT_GetRemoteStatus(unsigned char *script, void *script_object) {
    gScriptWorkRegister = GetRemoteStatus(gScriptWorkRegister);
    return script;
}
}

// --- script_get_tile_attribute ---
extern "C" {
extern "C" unsigned char *SCRIPT_GetTileAttribute(unsigned char *script, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    unsigned int xOffset;
    unsigned int yOffset;

    xOffset = SCRIPT_GetUInt(&script);
    yOffset = SCRIPT_GetUInt(&script);
    gScriptWorkRegister = M1_GetBlockAttributeIDAtPos(gBlockAnims, (unsigned int)(object->gob_xpos + (xOffset << 16)),
                                                      (unsigned int)(object->gob_ypos + (yOffset << 16)));
    return script;
}
}

// --- script_get_u_int ---

extern "C" {
unsigned int SCRIPT_GetUInt(unsigned char **cursor) {
    unsigned int value = (*cursor)[0] | ((*cursor)[1] << 8) | ((*cursor)[2] << 16) | ((*cursor)[3] << 24);
    *cursor += 4;
    return value;
}
}

// --- script_get_x_dir ---
extern "C" {
extern "C" unsigned char *SCRIPT_GetXDir(unsigned char *script, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    gScriptWorkRegister = object->gob_xpos - object->gob_xold;
    return script;
}
}

// --- script_init_object ---
extern "C" {
extern "C" void GOB_CallInit(void *, int);

extern "C" unsigned char *SCRIPT_InitObject(unsigned char *script, void *script_object) {
    auto *object = static_cast<void *>(script_object);
    GOB_CallInit(object, 0);
    return script;
}
}

// --- script_init_path ---
extern "C" {

extern "C" unsigned char *SCRIPT_InitPath(unsigned char *value, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    EnemyInitPath(object);
    return value;
}
}

// --- script_kill_player ---
// The original forwards the SECOND stack argument and then returns the first.
// EditedGex's callee signature hides that forwarded argument because it is unused.
extern "C" {

extern "C" unsigned char *SCRIPT_KillPlayer(unsigned char *cursor, void *script_object) {
    [[maybe_unused]] auto *object = static_cast<void *>(script_object);
    PlayerKill();
    return cursor;
}
}

// --- script_link_object ---
extern "C" {

extern "C" unsigned char *SCRIPT_LinkObject(unsigned char *script, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);

    object->gob_xpos = 0;
    object->gob_ypos = 0;
    GXObject *parent = static_cast<GXObject *>(gScriptObjectToPlaceBehind);
    object->set_parent(parent);
    GXObject *childView = parent->child();
    if (!childView) {
        parent->set_child(object);
        return script;
    }
    while (childView->sibling()) {
        childView = childView->sibling();
    }
    childView->set_sibling(object);
    object->set_sibling(nullptr);
    return script;
}
}

// --- script_link_object2 ---
extern "C" {

extern "C" unsigned char *SCRIPT_LinkObject2(unsigned char *script, void *script_object) {
    auto *gob = static_cast<GXObject *>(script_object);
    int field = *script++;
    gob->set_field_ptr(field, static_cast<GXObject *>(gScriptObjectToPlaceBehind));
    return script;
}
}

// --- script_lookup_object_data ---
extern "C" {
unsigned char *SCRIPT_LookupObjectData(unsigned char *script, void *script_object) {
    (void)script_object;
    const uint32_t index = static_cast<uint32_t>(gScriptWorkRegister) & 0xffffu;
    gScriptWorkLoadData = (gLevelMapGroups && index > 0) ? gLevelMapGroups[index - 1].glob : nullptr;
    gScriptWorkRegister = gScriptWorkLoadData ? 1 : 0;
    return script;
}
}

// --- script_make_splash ---
extern "C" {
extern "C" void EFECT_MakeSplash(void **);
extern "C" unsigned char *SCRIPT_MakeSplash(unsigned char *value, void *script_object) {
    auto *object = static_cast<void *>(script_object);
    EFECT_MakeSplash(static_cast<void **>(object));
    return value;
}
}

// --- script_move_to_hot_spot ---

extern "C" unsigned char *SCRIPT_MoveToHotSpot(unsigned char *scriptCursor, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    int dx;
    int dy;
    unsigned int hotspotGroup = *scriptCursor++;
    unsigned int hotspotIndex = *scriptCursor++;
    if (GOB_GetHotSpot(object, hotspotGroup, hotspotIndex, &dx, &dy)) {
        object->gob_xpos += dx;
        object->gob_lastDrawX = object->gob_xpos;
        object->gob_ypos += dy;
        object->gob_lastDrawY = object->gob_ypos;
    }
    return scriptCursor;
}
