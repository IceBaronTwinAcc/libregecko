#include "gex/engine/render_api.h"
#include "gex/engine/vram_uploads.h"
#include "gex/platform/renderer.h"

extern "C" {

void draw_cache_initialize(void);
void DRAW_Init(void) {
    gCelDrawBufferIndex = 0;
    gGraphicsGraphicsQueueSpriteDrawPacketsTable = &gCelDrawBuffers[gCelDrawBufferIndex];
    *gGraphicsGraphicsQueueSpriteDrawPacketsTable &= 0xffffff;
    gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag = 0;
    reset_vram_uploads();
    draw_cache_initialize();
    gex_renderer_reset_vram();
}
}
