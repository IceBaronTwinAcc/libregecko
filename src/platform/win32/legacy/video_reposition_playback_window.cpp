#include "gex/types.h"
#include "gex/win32_types.h"
extern "C" {
extern HWND gVideoWindow;
extern int gFullscreen;
extern int gGraphicsInputFrozen;
void window_calculate_video_rect(void *);
extern void(GEX_WINAPI *gWindowMoveFunctionPointer)(HWND, int, int, int, int, BOOL);
}

struct WinX_t {
    int X;
    int Y;
    int Width;
    int Height;
};

extern "C" void video_reposition_playback_window(void) {
    WinX_t windowRect;
    if (gVideoWindow != 0 && gFullscreen == 0 && gGraphicsInputFrozen == 0) {
        window_calculate_video_rect(&windowRect);
        gWindowMoveFunctionPointer(gVideoWindow, windowRect.X, windowRect.Y, windowRect.Width, windowRect.Height, 0);
    }
}
