#include "gex/types.h"
#include "gex/win32_types.h"
#include "gex/engine/video_window_rect.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include <cstdint>
#include "gex/engine/render_api.h"

struct GenericParams {
    unsigned long callback;
};
struct PutParams {
    unsigned long callback;
    WindowRect rect;
};
struct StatusParams {
    unsigned long callback;
    unsigned long value;
    unsigned long item;
    unsigned long track;
    unsigned long slot4;
    unsigned long slot5;
};

extern "C" {

void window_calculate_video_rect(WindowRect *);
void video_close_avi(void);
void video_show_avi_error(unsigned long);
GEX_WINIMPORT unsigned long GEX_WINAPI mciSendCommandA(unsigned int, unsigned int, uintptr_t, uintptr_t);

GEX_WINIMPORT int GEX_WINAPI MoveWindow(void *, int, int, int, int, int);

void video_resume_avi(void) {
    GenericParams generic;
    PutParams put;
    StatusParams statusParams;
    WindowRect rect;
    [[maybe_unused]] unsigned long error;
    [[maybe_unused]] int retries;

    if (gVideoAviWindowHandle != nullptr && gVideoStopCountdownState != 0) {
        window_calculate_video_rect(&rect);
        put.callback = 0;
        put.rect.X = rect.X;
        put.rect.Y = rect.Y;
        put.rect.Width = rect.Width;
        put.rect.Height = rect.Height;
        unsigned long error = mciSendCommandA(gVideoAviDeviceId, 0x842, 0x210002, reinterpret_cast<uintptr_t>(&put));
        int retries = 20;
        while (retries) {
            if (error)
                break;
            mciSendCommandA(gVideoAviDeviceId, 0x855, 0, reinterpret_cast<uintptr_t>(&generic));
            statusParams.callback = 0;
            statusParams.value = 0;
            statusParams.track = 0;
            statusParams.slot4 = 0;
            statusParams.item = 4;
            statusParams.slot5 = 0;
            error = mciSendCommandA(gVideoAviDeviceId, 0x814, 0x102, reinterpret_cast<uintptr_t>(&statusParams));
            if (statusParams.value != 0x211)
                break;
            gex_sleep(250);
            --retries;
        }
        if (retries == 0)
            video_close_avi();
        if (error) {
            video_show_avi_error(error);
            video_close_avi();
        }
        window_calculate_video_rect(&rect);
        MoveWindow(gVideoAviWindowHandle, rect.X, rect.Y, rect.Width, rect.Height, 0);
        gVideoStopCountdownState = 0;
    }
}
}