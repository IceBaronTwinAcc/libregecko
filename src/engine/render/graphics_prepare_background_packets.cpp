#include "gex/engine/render_api.h"
#include "gex/engine/render_records.h"
#include "gex/engine/palette_source.h"
#include "gex/engine/tile_packet_links.h"
#include "gex/engine/native_draw_cache.h"
#include "gex/platform/renderer.h"

static_assert(sizeof(DR_MODE) == 12 && sizeof(SPRT) == 20, "fixed software draw packet layout");
extern "C" {

extern unsigned int gGraphicsBackgroundPreparationMode;

DrawCacheEntry *image_clean_one(unsigned char *);
void tiles_set_packet_vram_offset(DR_MODE *, int, int, unsigned int);
void graphics_prepare_background_packets(unsigned int mode) {
    unsigned short clut;
    DR_MODE *dm;
    SPRT *sp;
    int x, y;
    if (mode == gGraphicsBackgroundPreparationMode && gGraphicsBackgroundPacketsReady) {
        auto *cached = image_clean_one(reinterpret_cast<unsigned char *>(gGraphicsBackgroundPacketPool));
        clut = select_tile_clean_one(gCurrentPaletteData, VramPixelEncoding::little_endian);
        const auto tpage =
            static_cast<uint16_t>(0x20 | ((cached->pos.x & 0x3c0) >> 6) | ((cached->pos.y & 0x100) >> 4));
        const int viewportLeft = gGraphicsRenderMode;
        const int viewportRight = gGraphicsViewportWidth > viewportLeft ? gGraphicsViewportWidth : 0x140;
        if (gex_renderer_uses_direct_submission()) {
            for (x = viewportLeft; x < viewportRight; x += 0x40)
                for (y = 0; y < 0xf0; y += 0x20) {
                    const gex::SpriteDraw draw{static_cast<int16_t>(x),
                                               static_cast<int16_t>(y),
                                               0x40,
                                               0x20,
                                               static_cast<uint8_t>(cached->pos.x << 2),
                                               static_cast<uint8_t>(cached->pos.y),
                                               tpage,
                                               clut,
                                               gPaletteFadeInitialBlue,
                                               gPaletteFadeInitialGreen,
                                               gPaletteFadeInitialRed,
                                               1,
                                               false,
                                               true};
                    gex_renderer_draw_sprite(&draw);
                }
            gGraphicsGraphicsPrepareBackgroundPacketsPointer = gGraphicsGraphicsQueueSpriteDrawPacketsTable;
            return;
        }
        dm = reinterpret_cast<DR_MODE *>(reserve_draw_bytes(0x18));
        tiles_set_packet_vram_offset(dm, 0, 1, tpage);
        dm[1] = dm[0];
        *gGraphicsGraphicsQueueSpriteDrawPacketsTable = tile_packet_link(&dm[1]);
        gGraphicsGraphicsQueueSpriteDrawPacketsTable = (int *)&dm[1];
        for (x = viewportLeft; x < viewportRight; x += 0x40)
            for (y = 0; y < 0xf0; y += 0x20) {
                sp = reinterpret_cast<SPRT *>(reserve_draw_bytes(0x28));
                sp->code = 0x64;
                sp->x0 = x;
                sp->y0 = y;
                sp->w = 0x40;
                sp->h = 0x20;
                sp->u0 = static_cast<unsigned char>(cached->pos.x << 2);
                sp->v0 = static_cast<unsigned char>(cached->pos.y);
                sp->clut = clut;
                sp->r0 = gPaletteFadeInitialBlue;
                sp->g0 = gPaletteFadeInitialGreen;
                sp->b0 = gPaletteFadeInitialRed;
                *(sp + 1) = sp[0];
                *gGraphicsGraphicsQueueSpriteDrawPacketsTable = tile_packet_link(&sp[1]);
                gGraphicsGraphicsQueueSpriteDrawPacketsTable = (int *)&sp[1];
            }
    } else if (mode != gGraphicsBackgroundPreparationMode) {
        gGraphicsBackgroundPreparationMode = mode;
        gGraphicsBackgroundPacketsReady = 0;
        gGraphicsDrawEnvironments[0][0x19] = gGraphicsDrawEnvironments[1][0x19] = (mode >> 7) & 0xf8;
        gGraphicsDrawEnvironments[0][0x1a] = gGraphicsDrawEnvironments[1][0x1a] = (mode >> 2) & 0xf8;
        gGraphicsDrawEnvironments[0][0x1b] = gGraphicsDrawEnvironments[1][0x1b] = mode << 3;
    }
    gGraphicsGraphicsPrepareBackgroundPacketsPointer = gGraphicsGraphicsQueueSpriteDrawPacketsTable;
}
}
