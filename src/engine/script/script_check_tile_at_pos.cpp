#include "gex/engine/level_api.h"
#include "gex/engine/script_api.h"
#include "gex/engine/unaligned.h"
#include "gex/engine/script_native.h"
#include "gex/game/object.h"
#include "gex/game/globals.h"

extern "C" {}

extern "C" unsigned char *SCRIPT_CheckTileAtPos(unsigned char *script, void *script_object) {
    GXObject *object = static_cast<GXObject *>(script_object);
    int idx1 = script[0];
    int idx2 = script[1];
    script++;

    int v2 = *object->scalar_field_ptr(idx2);
    int v1 = *object->scalar_field_ptr(idx1);

    int ebx = object->gob_ypos;
    int ebp = object->gob_xpos;

    int arg3 = v2 + ebx;
    int arg2 = v1 + ebp;

    int result = M1_GetBlockAttributeIDAtPos(gBlockAnims, arg2, arg3);
    result <<= 5;

    int ecx = gex::byte_offset_ref<int>(reinterpret_cast<const char *>(gTileAttributeTable) + result);
    gScriptWorkRegister = ecx;

    return script + 1;
}