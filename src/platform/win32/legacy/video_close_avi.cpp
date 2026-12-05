#include "gex/types.h"
#include "gex/win32_types.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include "gex/engine/render_api.h"
struct HWND__;
struct HDC__;
struct HPALETTE__;
typedef void *HPALETTE;

struct DirectDraw;
typedef long(GEX_WINAPI *CooperativeMethod)(DirectDraw *, HWND, DWORD);
struct DirectDraw {
    CooperativeMethod *lpVtbl;
};
extern "C" {

GEX_WINIMPORT BOOL GEX_WINAPI ShowWindow(HWND, int);
GEX_WINIMPORT BOOL GEX_WINAPI GetClientRect(HWND, RECT *);
GEX_WINIMPORT BOOL GEX_WINAPI BitBlt(HDC, int, int, int, int, HDC, int, int, DWORD);
GEX_WINIMPORT DWORD GEX_WINAPI mciSendCommandA(UINT, UINT, DWORD, DWORD_PTR);
GEX_WINIMPORT BOOL GEX_WINAPI IsWindow(HWND);
GEX_WINIMPORT void GEX_WINAPI OutputDebugStringA(const char *);
GEX_WINIMPORT HPALETTE GEX_WINAPI SelectPalette(HDC, HPALETTE, BOOL);
GEX_WINIMPORT UINT GEX_WINAPI RealizePalette(HDC);

extern HWND gVideoWindowHandle;

extern DirectDraw *gVideoDirectDrawInterface;

extern const char kStrVideoCloseAviWindowWait[];

extern HPALETTE gVideoAviPaletteHandle;
extern int *gVideoAviCloseCompletionFlag;

void video_show_avi_error_impl(DWORD);
void video_apply_display_mode_case_variant(int);
}
extern "C" void video_close_avi(void) {
    RECT clientRect;
    GexMciGenericParameters closeParameters;
    DWORD error;
    HWND videoWindow;
    if (gVideoAviWindowHandle != 0) {
        while (gGraphicsFlushSuppressed != 0)
            gex_sleep(0);
        ShowWindow(gVideoAviWindowHandle, 0);
        GetClientRect(gVideoWindowHandle, &clientRect);
        BitBlt(gAviDeviceContext, 0, 0, clientRect.right, clientRect.bottom, gAviDeviceContext, 0, 0, 0x42);
        if (gVideoCooperativeModeState != 0)
            gVideoDirectDrawInterface->lpVtbl[20](gVideoDirectDrawInterface, gVideoWindowHandle, 0x13);
        error = mciSendCommandA(gVideoAviDeviceId, 0x804, 2, (DWORD_PTR)&closeParameters);
        videoWindow = gVideoAviWindowHandle;
        gVideoAviDeviceId = 0;
        gVideoAviWindowHandle = 0;
        if (gVideoCooperativeModeState != 0)
            gVideoDirectDrawInterface->lpVtbl[20](gVideoDirectDrawInterface, gVideoWindowHandle, 8);
        if (error != 0)
            video_show_avi_error_impl(error);
        while (IsWindow(videoWindow)) {
            OutputDebugStringA(kStrVideoCloseAviWindowWait);
            gex_sleep(0);
        }
        gVideoStopCountdownState = 0;
        if (gAviDeviceContext != 0 && gVideoAviPaletteHandle != 0) {
            SelectPalette(gAviDeviceContext, gVideoAviPaletteHandle, 0);
            RealizePalette(gAviDeviceContext);
        }
    }
    if (gVideoAviCloseCompletionFlag != 0) {
        *gVideoAviCloseCompletionFlag = 1;
        gVideoAviCloseCompletionFlag = 0;
    }
    gVideoAviCloseState = 0;
    video_apply_display_mode_case_variant(gVideoCooperativeModeState);
}