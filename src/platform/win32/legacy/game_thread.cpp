#include "gex/engine/audio_api.h"
#include "gex/game/level_api.h"
#include "gex/types.h"
#include "gex/win32_types.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
extern "C" {
extern int gGameThreadArgument;
extern int GameMain(int);

unsigned long GEX_WINAPI GameThread(void *parameter) {
    while (!gGameIsPaused && !gGameMainLoopState)
        gex_sleep(0);
    return GameMain(gGameThreadArgument);
}
}