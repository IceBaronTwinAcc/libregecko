#include "gex/types.h"
#include "gex/win32_types.h"
typedef HANDLE HMENU;
typedef HANDLE HINSTANCE;
struct VramWindowRect {
    long left;
    long top;
    long right;
    long bottom;
};
extern "C" {
GEX_WINIMPORT BOOL GEX_WINAPI AdjustWindowRect(VramWindowRect *, DWORD, BOOL);
GEX_WINIMPORT int GEX_WINAPI GetSystemMetrics(int);
GEX_WINIMPORT HWND GEX_WINAPI CreateWindowExA(DWORD, const char *, const char *, DWORD, int, int, int, int, HWND, HMENU,
                                              HINSTANCE, void *);
GEX_WINIMPORT BOOL GEX_WINAPI ShowWindow(HWND, int);
GEX_WINIMPORT BOOL GEX_WINAPI UpdateWindow(HWND);
GEX_WINIMPORT HDC GEX_WINAPI GetDC(HWND);
GEX_WINIMPORT int GEX_WINAPI SetStretchBltMode(HDC, int);
GEX_WINIMPORT DWORD GEX_WINAPI CheckMenuItem(HMENU, unsigned int, unsigned int);
extern int gWindowScreenWidth;
extern HINSTANCE gApplicationInstanceHandle;
extern int gIsShowingVRAM;
extern char kStrGraphicsVramShowDebugVram[];
extern HWND gDebugVRAMWindow;
extern HDC gVRAMHDC;
extern HMENU gMenu;
void VRAM_Show(void) {
    int windowX;
    VramWindowRect windowRect = {0, 0, 0x400, 0x200};
    AdjustWindowRect(&windowRect, 0xcf0000, 0);
    windowX = GetSystemMetrics(0);
    if (windowX > 0x400)
        windowX = (GetSystemMetrics(0) - 0x400) / 2;
    else
        windowX = -gWindowScreenWidth;
    gDebugVRAMWindow = CreateWindowExA(0, kStrGraphicsVramShowDebugVram, kStrGraphicsVramShowDebugVram,
                                       gIsShowingVRAM == 0 ? 0xf0cf0000UL : 0x00cf0000UL, windowX, 0x180,
                                       windowRect.right - windowRect.left, windowRect.bottom - windowRect.top, 0, 0,
                                       gApplicationInstanceHandle, 0);
    ShowWindow(gDebugVRAMWindow, 10);
    UpdateWindow(gDebugVRAMWindow);
    gVRAMHDC = GetDC(gDebugVRAMWindow);
    SetStretchBltMode(gVRAMHDC, 3);
    gIsShowingVRAM = 1;
    CheckMenuItem(gMenu, 0x9c43, 8);
}
}
