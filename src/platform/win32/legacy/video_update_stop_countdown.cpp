#include "gex/types.h"
#include "gex/win32_types.h"
#include <cstdint>
#include "gex/platform/input.h"
#include "gex/platform/video.h"

extern "C" {
extern void *gState;
extern int gVideoStopCountdownActive;
extern int gVideoStopCountdownRemaining;
extern void *gWindow;
extern int(GEX_WINAPI *gWindowPostMessageFunctionPointer)(void *, unsigned int, unsigned int, long);

void video_update_stop_countdown(void) {
    if (gState && gVideoStopCountdownRemaining && !gVideoStopCountdownActive) {
        gVideoStopCountdownRemaining -= 0x11;
        if (gVideoStopCountdownRemaining <= 0) {
            gVideoStopCountdownRemaining = 0;
            gWindowPostMessageFunctionPointer(gWindow, 0x65b, 0, 0);
        }
    }
}
}
