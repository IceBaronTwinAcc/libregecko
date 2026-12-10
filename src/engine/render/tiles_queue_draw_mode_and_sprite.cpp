#include "gex/engine/render_api.h"
#include "gex/engine/render_commands.h"
#include "gex/engine/tile_packet_links.h"
#include "gex/platform/renderer.h"

#include <cstring>

extern "C" void tiles_set_packet_vram_offset(gex::DrawModeCommand *p, int tileRow, int baseOffset,
                                             unsigned int tileColumn);

namespace {
void queue_rect(int x, int y, int w, int h, unsigned colour, bool semi_transparent, std::uint8_t opacity) {
    if (opacity == 0 || (gPaletteFadeInitialRed == 0 && gPaletteFadeInitialGreen == 0 && gPaletteFadeInitialBlue == 0))
        return;
    const unsigned fr = gPaletteFadeInitialBlue >= 0x80 ? 256u : static_cast<unsigned>(gPaletteFadeInitialBlue) * 2u;
    const unsigned fg = gPaletteFadeInitialGreen >= 0x80 ? 256u : static_cast<unsigned>(gPaletteFadeInitialGreen) * 2u;
    const unsigned fb = gPaletteFadeInitialRed >= 0x80 ? 256u : static_cast<unsigned>(gPaletteFadeInitialRed) * 2u;
    const std::uint8_t fadedRed = static_cast<std::uint8_t>((((colour >> 7) & 0xf8u) * fr) >> 8);
    const std::uint8_t fadedGreen = static_cast<std::uint8_t>((((colour >> 2) & 0xf8u) * fg) >> 8);
    const std::uint8_t fadedBlue = static_cast<std::uint8_t>((((colour << 3) & 0xf8u) * fb) >> 8);

    int drawX = x >> 16;
    int drawW = w >> 16;
    if (gGraphicsFramebufferWidth > 320) {
        if (drawX == 0 && drawW >= 320) {
            drawX = 0;
            drawW = gGraphicsFramebufferWidth;
        } else {
            drawX += (gGraphicsFramebufferWidth - 320) / 2;
        }
    }
    if (gex_renderer_uses_direct_submission()) {
        const gex::SolidRectDraw draw{static_cast<int16_t>(drawX),
                                      static_cast<int16_t>(y >> 16),
                                      static_cast<int16_t>(drawW),
                                      static_cast<int16_t>(h >> 16),
                                      fadedRed,
                                      fadedGreen,
                                      fadedBlue,
                                      0,
                                      semi_transparent,
                                      opacity};
        gex_renderer_draw_solid_rect(&draw);
        return;
    }
    const bool alpha = opacity != 255;
    const unsigned bytes = alpha ? sizeof(gex::AlphaRectCommand) : sizeof(gex::SolidRectCommand);
    auto *storage = reserve_draw_bytes(bytes * 2);
    auto *tile = reinterpret_cast<gex::SolidRectCommand *>(storage);
    auto *mode = reinterpret_cast<gex::DrawModeCommand *>(reserve_draw_bytes(sizeof(gex::DrawModeCommand) * 2));
    tiles_set_packet_vram_offset(mode, 1, 1, 0);
    gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag = 0;
    tile->next_link = 0xffffff;
    tile->opcode = alpha ? gex::kOpcodeAlphaRect : gex::kOpcodeSolidRect;
    tile->x = static_cast<std::int16_t>(drawX);
    tile->y = static_cast<std::int16_t>(y >> 16);
    tile->width = static_cast<std::int16_t>(drawW);
    tile->height = static_cast<std::int16_t>(h >> 16);
    tile->red = fadedRed;
    tile->green = fadedGreen;
    tile->blue = fadedBlue;
    if (alpha)
        reinterpret_cast<gex::AlphaRectCommand *>(storage)->opacity = opacity;
    if (semi_transparent)
        tile->opcode |= gex::kFlagSemiTransparent;
    mode[1] = mode[0];
    auto *linked_tile = storage + bytes;
    std::memcpy(linked_tile, storage, bytes);
    mode[1].next_link = tile_packet_link(linked_tile);
    *gGraphicsGraphicsQueueSpriteDrawPacketsTable = tile_packet_link(&mode[1]);
    gGraphicsGraphicsQueueSpriteDrawPacketsTable = reinterpret_cast<int *>(linked_tile);
}
} // namespace

extern "C" void tiles_queue_draw_mode_and_sprite(void *, int x, int y, int w, int h, unsigned colour, unsigned flags) {
    queue_rect(x, y, w, h, colour, (flags & 0x8080) != 0, 255);
}

void gex::draw_alpha_rect(int x, int y, int width, int height, unsigned color, std::uint8_t opacity) {
    queue_rect(x, y, width, height, color, false, opacity);
}
