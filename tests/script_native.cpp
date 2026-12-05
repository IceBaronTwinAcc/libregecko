#include "gex/engine/script_native.h"
#include "gex/game/object.h"
#include "gex/engine/unaligned.h"

#include <cstdint>
#include <cstdio>

extern "C" {
unsigned char *SCRIPT_SetFrameGroup(unsigned char *, void *);
unsigned char *SCRIPT_SetFrameIndex(unsigned char *, void *);
unsigned char *SCRIPT_ClearMidPoint(unsigned char *, void *);
#ifdef GEX_NATIVE_SCRIPT_PROBE
unsigned char *SCRIPT_AddWorkField(unsigned char *, void *);
unsigned char *SCRIPT_SubWorkField(unsigned char *, void *);
unsigned char *SCRIPT_GetLevelStatus(unsigned char *, void *);
unsigned char *SCRIPT_ModWorkField(unsigned char *, void *);
unsigned char *SCRIPT_DrawObject(unsigned char *, void *);
int EVENT_ExtractShort(unsigned char **);
extern unsigned char gLevelRemoteCollectionFlags[0x90];
#endif
extern int gScriptWorkRegister;
}

#ifdef GEX_NATIVE_SCRIPT_PROBE
struct InvalidScriptCallback {};
extern "C" {
int gScriptWorkRegister;
unsigned char gLevelRemoteCollectionFlags[0x90];
void *drawn_object;
void GOB_DisplayObjectScaleAndRotate(void *object) {
    drawn_object = object;
}
void ClearStartDoor() {}
extern gex::ScriptNative const gScriptNativeFunctionTable[gex::script_native_count] = {
    SCRIPT_SetFrameGroup,
    SCRIPT_SetFrameIndex,
    SCRIPT_ClearMidPoint,
};
[[noreturn]] void SCRIPT_ExitScriptError(char *) {
    throw InvalidScriptCallback{};
}
}
#endif

int main() {
    unsigned char cursor[3]{};
    GXObject object{};
    const auto saved = gScriptWorkRegister;
    gScriptWorkRegister = 37;
    const gex::ScriptNative callbacks[]{
        SCRIPT_SetFrameGroup,
        SCRIPT_SetFrameIndex,
        SCRIPT_ClearMidPoint,
    };
    bool ok = true;
    for (auto callback : callbacks)
        ok &= callback(cursor + 1, &object) == cursor + 1;
    ok &= object.gob_currentFrameGroup == 37 && object.gob_currentFrameIndex == 37;
    GXObject frame_object{};
    gScriptWorkRegister = UINT32_C(0x80000001);
    ok &= SCRIPT_SetFrameGroup(cursor + 1, &frame_object) == cursor + 1;
    gScriptWorkRegister = UINT32_MAX;
    ok &= SCRIPT_SetFrameIndex(cursor + 1, &frame_object) == cursor + 1;
    ok &= static_cast<uint32_t>(frame_object.gob_currentFrameGroup) == UINT32_C(0x80000001) &&
          static_cast<uint32_t>(frame_object.gob_currentFrameIndex) == UINT32_MAX;
    gScriptWorkRegister = saved;
#ifdef GEX_NATIVE_SCRIPT_PROBE
    GXObject fields{};
    cursor[0] = 5;
    *fields.scalar_field_ptr(5) = static_cast<int32_t>(UINT32_MAX);
    gScriptWorkRegister = UINT32_C(0x80000000);
    ok &= SCRIPT_AddWorkField(cursor, &fields) == cursor + 1 && gScriptWorkRegister == INT32_MAX;
    ok &= SCRIPT_SubWorkField(cursor, &fields) == cursor + 1 && gScriptWorkRegister == UINT32_C(0x80000000);
    *fields.scalar_field_ptr(5) = static_cast<int32_t>(UINT32_C(0x80000000));
    gScriptWorkRegister = 0;
    ok &= SCRIPT_SubWorkField(cursor, &fields) == cursor + 1 && gScriptWorkRegister == UINT32_C(0x80000000);
    cursor[0] = 0x8f;
    gLevelRemoteCollectionFlags[0x8f] = 0xff;
    ok &= SCRIPT_GetLevelStatus(cursor, nullptr) == cursor + 1 && gScriptWorkRegister == 0xff;
    cursor[0] = 0x90;
    try {
        SCRIPT_GetLevelStatus(cursor, nullptr);
        ok = false;
    } catch (const InvalidScriptCallback &) {
    }
    cursor[0] = 5;
    *fields.scalar_field_ptr(5) = 3;
    gScriptWorkRegister = static_cast<uint32_t>(-7);
    ok &= SCRIPT_ModWorkField(cursor, &fields) == cursor + 1 && gScriptWorkRegister == UINT32_MAX;
    gScriptWorkRegister = UINT32_C(0x80000000);
    *fields.scalar_field_ptr(5) = static_cast<int32_t>(UINT32_MAX);
    try {
        SCRIPT_ModWorkField(cursor, &fields);
        ok = false;
    } catch (const InvalidScriptCallback &) {
    }
    *fields.scalar_field_ptr(5) = 0;
    try {
        SCRIPT_ModWorkField(cursor, &fields);
        ok = false;
    } catch (const InvalidScriptCallback &) {
    }
    fields.gob_flags2 = UINT32_C(0x80000001);
    ok &= SCRIPT_DrawObject(cursor, &fields) == cursor && drawn_object == &fields &&
          fields.gob_flags2 == UINT32_C(0x81000001);
    unsigned char signed_input[]{0, 0, 0x80, 0};
    auto *signed_cursor = signed_input + 1;
    ok &= EVENT_ExtractShort(&signed_cursor) == INT16_MIN && signed_cursor == signed_input + 3;
    gScriptWorkRegister = saved;
    if (sizeof(void *) > sizeof(uint32_t))
        ok &= reinterpret_cast<uintptr_t>(cursor) > UINT32_MAX;
    ok &= gex::call_script_native(0, cursor + 1, &object) == cursor + 1;
    const unsigned invalid_indices[]{3, gex::script_native_count};
    for (unsigned index : invalid_indices) {
        try {
            gex::call_script_native(index, cursor, &object);
            ok = false;
        } catch (const InvalidScriptCallback &) {
        }
    }
#endif
    if (!ok)
        std::fputs("native script callback truncated its cursor or changed object arguments\n", stderr);
    return ok ? 0 : 1;
}
