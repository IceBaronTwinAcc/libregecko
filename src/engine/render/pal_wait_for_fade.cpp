#include "gex/engine/render_api.h"
#include "gex/engine/debug.h"
#include "gex/engine/tile_packet_links.h"
#include "gex/platform/renderer.h"
extern "C" {

extern char kStrGraphicsRuntimePALWaitForFade[];

void graphics_step_color_transition(void);
void graphics_request_redraw(int flag);
int UpdateTimer(void);
void pal_wait_for_fade(void) {
    unsigned char r;
    unsigned char g;
    unsigned char b;
    r = gPaletteFadeInitialBlue;
    g = gPaletteFadeInitialGreen;
    b = gPaletteFadeInitialRed;
    TracePrintf_Debug(kStrGraphicsRuntimePALWaitForFade);
    if (gex_renderer_uses_direct_submission()) {
        const int prevRedraw = gGraphicsRedrawRequested;
        gGraphicsRedrawRequested = 2;
        while (gGraphicsCelDrawBufferPointer && gObjectPalWaitFadeStateFlag) {
            graphics_step_color_transition();
            UpdateTimer();
            graphics_request_redraw(1);
        }
        gGraphicsRedrawRequested = prevRedraw;
        return;
    }
    if (gGraphicsCelDrawBufferPointer) {
        if (gObjectPalWaitFadeStateFlag)
            do {
                for (auto *packet = tile_packet_at(*gGraphicsCelDrawBufferPointer); packet;
                     packet = tile_packet_at(*packet)) {
                    auto *color = reinterpret_cast<unsigned char *>(packet + 1);
                    if (color[3] && color[3] != 0xe1) {
                        if (r == color[0])
                            color[0] = gPaletteFadeInitialBlue;
                        else
                            color[0] = gPaletteFadeInitialBlue * color[0] / r;
                        if (g == color[1])
                            color[1] = gPaletteFadeInitialGreen;
                        else
                            color[1] = gPaletteFadeInitialGreen * color[1] / g;
                        if (b == color[2])
                            color[2] = gPaletteFadeInitialRed;
                        else
                            color[2] = gPaletteFadeInitialRed * color[2] / b;
                    }
                }
                gex_renderer_submit_packets(*gGraphicsCelDrawBufferPointer);
                r = gPaletteFadeInitialBlue;
                g = gPaletteFadeInitialGreen;
                b = gPaletteFadeInitialRed;
                if (!gPaletteFadeInitialBlue)
                    r = 1;
                if (!gPaletteFadeInitialGreen)
                    g = 1;
                if (!gPaletteFadeInitialRed)
                    b = 1;
                graphics_step_color_transition();
                UpdateTimer();
                graphics_request_redraw(1);
            } while (gObjectPalWaitFadeStateFlag);
    }
}
}
