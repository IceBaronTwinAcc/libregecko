#include "gex/types.h"
#include "gex/win32_types.h"
#include "gex/engine/globals.h"
typedef void *HMENU;

extern "C" {

extern HMENU gFullscreenWindowMenuHandle;
extern WINDOWPLACEMENT gGraphicsVideoTryFullscreenModeStateValueSlot2;
GEX_WINIMPORT BOOL GEX_WINAPI GetWindowPlacement(HWND, WINDOWPLACEMENT *);
GEX_WINIMPORT LONG GEX_WINAPI GetWindowLongA(HWND, int);
GEX_WINIMPORT LONG GEX_WINAPI SetWindowLongA(HWND, int, LONG);
GEX_WINIMPORT BOOL GEX_WINAPI SetMenu(HWND, HMENU);
GEX_WINIMPORT BOOL GEX_WINAPI SetWindowPlacement(HWND, const WINDOWPLACEMENT *);
int DDRAW_SetResolution(int, int);
}
extern "C" int video_try_fullscreen_mode(int WidthAndHeight, int removeMenuDuringSwitch, int isFullscreen) {
    UINT windowStyle;
    int resolutionResult;
    // Save the windowed placement so a failed mode switch can restore it.
    gGraphicsVideoTryFullscreenModeStateValueSlot2.length = 0x2c;
    GetWindowPlacement(gMainWindowHandle, &gGraphicsVideoTryFullscreenModeStateValueSlot2);
    windowStyle = GetWindowLongA(gMainWindowHandle, -0x10);
    SetWindowLongA(gMainWindowHandle, -0x10, windowStyle & 0xff30ffff);
    if (removeMenuDuringSwitch != 0)
        SetMenu(gMainWindowHandle, 0);
    resolutionResult = DDRAW_SetResolution(WidthAndHeight, isFullscreen);
    if (resolutionResult != 0)
        return 1;
    windowStyle = GetWindowLongA(gMainWindowHandle, -0x10);
    SetWindowLongA(gMainWindowHandle, -0x10, windowStyle | 0xcf0000);
    SetMenu(gMainWindowHandle, gFullscreenWindowMenuHandle);
    SetWindowPlacement(gMainWindowHandle, &gGraphicsVideoTryFullscreenModeStateValueSlot2);
    return 0;
}