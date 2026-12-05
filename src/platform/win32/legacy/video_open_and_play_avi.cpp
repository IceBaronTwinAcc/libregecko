#include "gex/types.h"
#include "gex/win32_types.h"
#include "gex/engine/video_window_rect.h"

struct MCI_DGV_SET_PARMS {
    DWORD dwSpeed;
    DWORD dwTimeFormat;
    DWORD dwAudio;
    DWORD dwFileFormat;
    DWORD_PTR dwCallback;
};
struct MCI_DGV_STATUS_PARMS {
    DWORD_PTR dwCallback;
    DWORD_PTR dwReturn;
    DWORD dwItem;
    DWORD dwTrack;
    char *lpstrDrive;
    DWORD dwReference;
};

struct MCI_DGV_WINDOW_PARMS {
    DWORD_PTR dwCallback;
    HWND hWnd;
    UINT nCmdShow;
    const char *lpstrText;
};

struct MCI_DGV_OPEN_PARMS {
    DWORD_PTR dwCallback;
    UINT wDeviceID;
    const char *lpstrDeviceType;
    const char *lpstrElementName;
    const char *lpstrAlias;
    DWORD dwStyle;
    HWND hWndParent;
};
struct MCI_PLAY_PARMS {
    DWORD_PTR dwCallback;
    DWORD dwFrom;
    DWORD dwTo;
};

extern "C" {
extern int gFullscreen;
extern int gVideoAviLoaded;
extern int gVideoStopCountdownArmed;
extern HWND gMainWindow;
extern char kStrVideoAviPlaybackAvivideo[];
extern UINT gMCIDevice;
extern HWND gVideoWindow;
extern DWORD gVideoStopCountdownDeadline;
extern long *gVideoAviPlaybackPointer001;

void video_apply_display_mode(int value);
void window_calculate_video_rect(WindowRect *rect);
void gex_recovered_game_unpause(void);
void video_show_avi_error(DWORD error);

GEX_WINIMPORT DWORD GEX_WINAPI mciSendCommandA(UINT device, UINT message, DWORD flags, DWORD_PTR parameters);
GEX_WINIMPORT int GEX_WINAPI MoveWindow(HWND window, int x, int y, int width, int height, int repaint);
GEX_WINIMPORT HWND GEX_WINAPI GetForegroundWindow(void);
}

extern "C" void video_open_and_play_avi(char *aviPath, long *completionFlag) {
    MCI_DGV_SET_PARMS setParams;
    MCI_DGV_STATUS_PARMS statusParams;
    GexMciGenericParameters realizeParams;
    MCI_DGV_WINDOW_PARMS windowParams;
    WindowRect rect;
    MCI_DGV_OPEN_PARMS openParams;
    MCI_PLAY_PARMS playParams;
    DWORD error;

    gVideoAviLoaded = 1;
    gVideoStopCountdownArmed = 0;
    video_apply_display_mode(gFullscreen);

    openParams.dwCallback = 0;
    openParams.wDeviceID = 0;
    openParams.lpstrDeviceType = kStrVideoAviPlaybackAvivideo;
    openParams.lpstrElementName = aviPath;
    openParams.lpstrAlias = 0;
    openParams.dwStyle = 0x40000000UL;
    openParams.hWndParent = gMainWindow;

    error = mciSendCommandA(0, 0x803, 0x32200UL, (DWORD_PTR)&openParams);
    if (error == 0) {
        gMCIDevice = openParams.wDeviceID;
        statusParams.dwItem = 0x4001;
        error = mciSendCommandA(gMCIDevice, 0x814, 0x100UL, (DWORD_PTR)&statusParams);
        if (error == 0) {
            gVideoWindow = (HWND)statusParams.dwReturn;
            setParams.dwTimeFormat = 0;
            error = mciSendCommandA(gMCIDevice, 0x80d, 0x400UL, (DWORD_PTR)&setParams);
            if (error == 0) {
                statusParams.dwItem = 1;
                error = mciSendCommandA(gMCIDevice, 0x814, 0x100UL, (DWORD_PTR)&statusParams);
                if (error == 0) {
                    gVideoStopCountdownDeadline = statusParams.dwReturn + 2000;
                    error = mciSendCommandA(gMCIDevice, 0x840, 0x10000UL, (DWORD_PTR)&realizeParams);
                    if (error == 0) {
                        window_calculate_video_rect(&rect);
                        MoveWindow(gVideoWindow, rect.X, rect.Y, rect.Width, rect.Height, 0);

                        windowParams.dwCallback = 0;
                        windowParams.hWnd = 0;
                        windowParams.nCmdShow = 5;
                        windowParams.lpstrText = 0;
                        error = mciSendCommandA(gMCIDevice, 0x841, 0x40000UL, (DWORD_PTR)&windowParams);
                        if (error == 0) {
                            playParams.dwCallback = (DWORD_PTR)gMainWindow;
                            playParams.dwFrom = 0;
                            playParams.dwTo = 0;
                            error = mciSendCommandA(gMCIDevice, 0x806, 0x1000001UL, (DWORD_PTR)&playParams);
                            if (error == 0) {
                                gVideoAviPlaybackPointer001 = completionFlag;
                                if (GetForegroundWindow() == gMainWindow)
                                    return;
                                gex_recovered_game_unpause();
                                return;
                            }
                        }
                    }
                }
            }
        }
    }

    video_show_avi_error(error);
    gVideoWindow = 0;
    *completionFlag = 1;
}