#include "gex/engine/quarter_sine.h"

extern "C" GEX_WINIMPORT s32 GEX_WINAPI DirectDrawCreate(void*, void*, void*);
extern "C" s32 GEX_WINAPI sub_00409876(void* guid, void* directDraw, void* outer) {
    return DirectDrawCreate(guid, directDraw, outer);
}

