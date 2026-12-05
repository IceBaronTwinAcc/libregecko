
#include "gex/platform/input.h"
#include "gex/platform/video.h"
#include "gex/engine/globals.h"

extern "C" void PostMessageCloseWindow(void) {
    gex_post_window_close();
}