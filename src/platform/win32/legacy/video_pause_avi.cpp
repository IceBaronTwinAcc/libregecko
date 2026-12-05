#include "gex/types.h"
#include "gex/win32_types.h"
#include <cstdint>
#include "gex/platform/input.h"
#include "gex/platform/video.h"
#include "gex/engine/render_api.h"

extern "C" {

extern DWORD(GEX_WINAPI *mci_send_command_function_pointer)(UINT, unsigned int, unsigned int, DWORD_PTR);
void video_show_avi_error(DWORD);
void video_close_avi(void);
}

extern "C" void video_pause_avi(void) {
    DWORD errorCode;
    unsigned char commandResultBuffer[4];
    if (gVideoAviWindowHandle != nullptr) {
        errorCode = mci_send_command_function_pointer(gVideoAviDeviceId, 0x809, 2, (DWORD_PTR)commandResultBuffer);
        if (errorCode != 0) {
            video_show_avi_error(errorCode);
            video_close_avi();
            return;
        }
        gVideoStopCountdownState = 1;
    }
}
