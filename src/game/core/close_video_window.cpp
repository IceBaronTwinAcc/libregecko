#include "gex/platform/input.h"
#include "gex/platform/video.h"
extern "C" void CloseVideoWindow() {
    gex_cancel_intro_video();
}