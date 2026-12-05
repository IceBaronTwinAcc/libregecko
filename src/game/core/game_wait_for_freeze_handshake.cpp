#include "gex/engine/render_api.h"
#include "gex/game/globals.h"
#include "gex/game/level_api.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
extern "C" {
extern int gWindowHandleInitialized;
extern void window_present_backdrop_after_validation(void);

int game_wait_for_freeze_handshake(void) {
    if (gLevelFlowControllerState != 2 && gLevelFlowControllerState != 6)
        return 0;
    gGraphicsRedrawRequested = 1;
    while (gGameGameStateFlagSlot3) {
        if (gGameMainLoopState)
            break;
        gex_sleep(0);
        if (gWindowHandleInitialized)
            window_present_backdrop_after_validation();
    }
    return 1;
}
}