#include "gex/engine/render_api.h"
#include "gex/engine/debug.h"
#include "gex/engine/image_cache.h"
// --- gfx_close_graphics ---
extern "C" {
extern "C" {
extern char kStrGraphicsRuntimeGFXCloseGraphics[];
}
extern "C" void gfx_close_graphics() {
    GFX_SetGraphicsInited(0);
    TracePrintf_Debug(kStrGraphicsRuntimeGFXCloseGraphics);
}
}

// --- gfx_draw_rect_helper ---
extern "C" {
extern "C" {
extern int gLevelMapPaletteFadeState;
}
extern "C" void GFX_DrawRectHelper(int p1, int p2, int p3, int p4, unsigned int p5, unsigned int p6) {
    tiles_queue_draw_mode_and_sprite(&gLevelMapPaletteFadeState, p1, p2, p3, p4, p5, p6);
}
}

// --- gfx_fade ---
extern "C" {
void GFX_Fade(int duration, int redMin, int redMax, int greenMin, int greenMax, int blueMin, int blueMax) {
    gObjectPalWaitFadeStateFlag = 1;
    if (redMax < redMin)
        redMax = redMin;
    if (greenMax < greenMin)
        greenMax = greenMin;
    if (blueMax < blueMin)
        blueMax = blueMin;
    gFadeTargetRedFixed = (redMin + redMax + 1) * 0x8000;
    gFadeTargetGreenFixed = (greenMin + greenMax + 1) * 0x8000;
    gFadeTargetBlueFixed = (blueMin + blueMax + 1) * 0x8000;
    if (duration != 0) {
        gFadeStepRedFixed = (gFadeTargetRedFixed - gPaletteFadeCurrentRed) / duration;
        gFadeStepGreenFixed = (gFadeTargetGreenFixed - gPaletteFadeCurrentGreen) / duration;
        gFadeStepBlueFixed = (gFadeTargetBlueFixed - gPaletteFadeCurrentBlue) / duration;
        return;
    }
    unsigned char r = (unsigned char)(gFadeTargetRedFixed >> 16);
    unsigned char g = (unsigned char)(gFadeTargetGreenFixed >> 16);
    unsigned char b = (unsigned char)(gFadeTargetBlueFixed >> 16);
    gPaletteFadeInitialBlue = r;
    gPaletteFadeInitialGreen = g;
    gPaletteFadeInitialRed = b;
    gGraphicsGraphicsResolveSpriteModulationColorStateFlag = r + (((b << 8) + g) << 8);
}
}

// --- gfx_free_image_cache ---
extern "C" {

extern "C" void GFX_FreeImageCache() {
    if (gGraphicsRmTextureCacheEntries != 0)
        gGraphicsRmTextureCacheEntries = 0;
}
}

// --- gfx_init ---
extern "C" {
extern char kStrGraphicsRuntimeGFXInit[];

int graphics_init_vram_and_modulation_table();
unsigned int graphics_init_success_stub();
void gfx_initialize_render_surfaces(void) {
    GfxBuffer *viewports = reinterpret_cast<GfxBuffer *>(gGraphicsDisplayViewports);
    GfxSurface *drawEnvironments = reinterpret_cast<GfxSurface *>(gGraphicsDrawEnvironments);
    TracePrintf_Debug(kStrGraphicsRuntimeGFXInit);
    graphics_init_vram_and_modulation_table();
    graphics_init_success_stub();
    graphics_init_display_viewport(&viewports[0], 0, 0, 320, 240);
    graphics_init_display_viewport(&viewports[1], 0, 240, 320, 240);
    graphics_init_draw_environment(&drawEnvironments[0], 0, 240, 320, 240);
    graphics_init_draw_environment(&drawEnvironments[1], 0, 0, 320, 240);
    drawEnvironments[1].flag17 = 1;
    drawEnvironments[0].flag17 = 1;
    drawEnvironments[1].flag18 = 1;
    drawEnvironments[0].flag18 = 1;
    drawEnvironments[1].flag16 = 0;
    drawEnvironments[0].flag16 = 0;
    gGraphicsActiveBufferIndex = 0;
}
}

// --- gfx_init_backdrop ---
extern "C" {
extern "C" void gfx_initialize_backdrop() {
    if (gGraphicsGfxStateFlag == 0) {
        graphics_draw_keyed_window_backdrop();
        GFX_Flush();
        gGraphicsGfxStateFlag = 1;
    }
}
}

// --- gfx_set_graphics_inited ---
extern "C" {
extern "C" {
extern char gGraphicsInitialized;
}

extern "C" void GFX_SetGraphicsInited(char initialized) {
    gGraphicsInitialized = initialized;
}
}
