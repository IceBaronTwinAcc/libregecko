#include "gex/win32_types.h"

extern "C" int gIsShowingVRAM;
extern "C" void *gDebugVRAMWindow;
extern "C" void *gMenu;
extern "C" int(GEX_WINAPI *gGraphicsVramCallback)(void *);
extern "C" int(GEX_WINAPI *gGraphicsVramCallbackSlot2)(void *, unsigned int, unsigned int);

extern "C" void VRAM_Hide(void) {
    if (gIsShowingVRAM != 0) {
        gGraphicsVramCallback(gDebugVRAMWindow);
        gGraphicsVramCallbackSlot2(gMenu, 0x9c43, 0);
        gDebugVRAMWindow = 0;
        gIsShowingVRAM = 0;
    }
}
