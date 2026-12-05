#include "gex/types.h"
#include "gex/win32_types.h"
#include <cstdint>
#include "gex/platform/input.h"
#include "gex/platform/video.h"
#include "gex/engine/globals.h"
#include "gex/engine/render_api.h"
#include "gex/game/globals.h"

typedef struct WRECT {
    int x, y, w, h;
} WRECT;
extern "C" {
GEX_WINIMPORT int GEX_WINAPI ShowWindow(void *, int);
GEX_WINIMPORT void *GEX_WINAPI GetForegroundWindow(void);
GEX_WINIMPORT long GEX_WINAPI GetWindowLongA(void *, int);
GEX_WINIMPORT long GEX_WINAPI SetWindowLongA(void *, int, long);
GEX_WINIMPORT int GEX_WINAPI SetMenu(void *, void *);
GEX_WINIMPORT int GEX_WINAPI IsIconic(void *);
GEX_WINIMPORT int GEX_WINAPI SetWindowPlacement(void *, WINDOWPLACEMENT *);
GEX_WINIMPORT void *GEX_WINAPI SelectPalette(void *, void *, int);
GEX_WINIMPORT unsigned int GEX_WINAPI RealizePalette(void *);
GEX_WINIMPORT int GEX_WINAPI MoveWindow(void *, int, int, int, int, int);
GEX_WINIMPORT int GEX_WINAPI SetForegroundWindow(void *);
extern unsigned int gWindowShowCommand;
extern unsigned int gVideoDisplayModeChangeState;
extern unsigned int kDisplayModeLookupTable[];

extern unsigned int gVideoDisplayModeState, gVideoDisplayChangeInProgress;

extern void *gMainWindowMenuHandle, *gMainWindowDeviceContext, *gVideoDisplayPaletteHandle;
extern WINDOWPLACEMENT gWindowPlacement;
int DDRAW_SetResolution(int, int);
int video_try_fullscreen_mode(int, int, int);
void media_stop_mci_playback(void);
void window_calculate_video_rect(WRECT *);
void video_apply_display_mode(int mode) {
    WRECT r;
    int targetMode;
    int isFullscreen;
    void *foregroundWindow;
    [[maybe_unused]] unsigned int dispatchKey;
    [[maybe_unused]] unsigned int dispatch;
    targetMode = gWindowErrorType ? 0 : mode;
    isFullscreen = gVideoAviCloseState && gWindowShowCommand == 8 ? 0 : 1;
    if (targetMode == gVideoCooperativeModeState) {
        if (targetMode) {
            if (isFullscreen) {
                if (gVideoDisplayModeChangeState == 8) {
                    if (gVideoAviWindowHandle)
                        ShowWindow(gVideoAviWindowHandle, 0);
                    DDRAW_SetResolution(gVideoDisplayModeState, isFullscreen);
                    if (gVideoAviWindowHandle)
                        ShowWindow(gVideoAviWindowHandle, 5);
                }
            } else if (gVideoDisplayModeChangeState != 8) {
                if (gVideoAviWindowHandle)
                    ShowWindow(gVideoAviWindowHandle, 0);
                DDRAW_SetResolution(gVideoDisplayModeState, isFullscreen);
                if (gVideoAviWindowHandle)
                    ShowWindow(gVideoAviWindowHandle, 5);
            }
        }
        return;
    }
    foregroundWindow = GetForegroundWindow();
    if (gVideoAviWindowHandle)
        ShowWindow(gVideoAviWindowHandle, 0);
    gVideoDisplayChangeInProgress = 1;
    switch (((unsigned int)gVideoCooperativeModeState << 4) | (unsigned int)targetMode) {
    case 1:
        if (!video_try_fullscreen_mode(0x640480, 0, isFullscreen))
            targetMode = 0;
        break;
    case 2:
        if (!video_try_fullscreen_mode(0x320240, 1, isFullscreen))
            targetMode = 0;
        break;
    case 0x10:
    case 0x20:
        DDRAW_SetResolution(0, 1);
        SetWindowLongA(gMainWindowHandle, -0x10, GetWindowLongA(gMainWindowHandle, -0x10) | 0xcf0000);
        SetMenu(gMainWindowHandle, gMainWindowMenuHandle);
        if (IsIconic(gMainWindowHandle))
            gWindowPlacement.showCmd = 7;
        SetWindowPlacement(gMainWindowHandle, &gWindowPlacement);
        if (gVideoDisplayModeChangeState == 8 && gMainWindowDeviceContext && gVideoDisplayPaletteHandle) {
            SelectPalette(gMainWindowDeviceContext, gVideoDisplayPaletteHandle, 0);
            RealizePalette(gMainWindowDeviceContext);
        }
        break;
    case 0x12:
        SetMenu(gMainWindowHandle, 0);
        if (!DDRAW_SetResolution(0x320240, isFullscreen)) {
            SetMenu(gMainWindowHandle, gMainWindowMenuHandle);
            targetMode = gVideoCooperativeModeState;
        }
        break;
    case 0x21:
        if (!DDRAW_SetResolution(0x640480, isFullscreen))
            targetMode = gVideoCooperativeModeState;
        else
            SetMenu(gMainWindowHandle, gMainWindowMenuHandle);
        break;
    }
    gVideoCooperativeModeState = targetMode;
    gVideoDisplayChangeInProgress = 0;
    if (gVideoAviWindowHandle) {
        media_stop_mci_playback();
        window_calculate_video_rect(&r);
        MoveWindow(gVideoAviWindowHandle, r.x, r.y, r.w, r.h, 0);
        ShowWindow(gVideoAviWindowHandle, 5);
    }
    SetForegroundWindow(foregroundWindow);
}
}
