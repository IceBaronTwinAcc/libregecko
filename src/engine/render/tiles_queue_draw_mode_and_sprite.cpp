#include "gex/engine/render_api.h"
#include "gex/engine/render_commands.h"
#include "gex/engine/tile_packet_links.h"
#include "gex/platform/renderer.h"
extern "C" {

void tiles_set_packet_vram_offset(gex::DrawModeCommand *p, int tileRow, int baseOffset, unsigned int tileColumn);
void tiles_queue_draw_mode_and_sprite(void *unused, int x, int y, int w, int h, unsigned int colour,
                                      unsigned int flags) {
    int drawX = x >> 16;
    int drawW = w >> 16;
    if (gGraphicsFramebufferWidth > 320) {
        if (drawX <= 0 && drawW >= 320) {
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
                                      static_cast<uint8_t>((colour >> 7) & 0xf8),
                                      static_cast<uint8_t>((colour >> 2) & 0xf8),
                                      static_cast<uint8_t>(colour << 3),
                                      0,
                                      (flags & 0x8080) != 0};
        gex_renderer_draw_solid_rect(&draw);
        return;
    }
    auto *tile = reinterpret_cast<gex::SolidRectCommand *>(reserve_draw_bytes(sizeof(gex::SolidRectCommand) * 2));
    auto *mode = reinterpret_cast<gex::DrawModeCommand *>(reserve_draw_bytes(sizeof(gex::DrawModeCommand) * 2));
    tiles_set_packet_vram_offset(mode, 1, 1, 0);
    gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag = 0;
    tile->opcode = gex::kOpcodeSolidRect;
    tile->x = static_cast<std::int16_t>(drawX);
    tile->y = static_cast<std::int16_t>(y >> 16);
    tile->width = static_cast<std::int16_t>(drawW);
    tile->height = static_cast<std::int16_t>(h >> 16);
    tile->red = static_cast<std::uint8_t>((colour >> 7) & 0xf8);
    tile->green = static_cast<std::uint8_t>((colour >> 2) & 0xf8);
    tile->blue = static_cast<std::uint8_t>(colour << 3);
    if (flags & 0x8080)
        tile->opcode |= gex::kFlagSemiTransparent;
    mode[1] = mode[0];
    tile[1] = tile[0];
    mode[1].next_link = tile_packet_link(&tile[1]);
    *gGraphicsGraphicsQueueSpriteDrawPacketsTable = tile_packet_link(&mode[1]);
    gGraphicsGraphicsQueueSpriteDrawPacketsTable = reinterpret_cast<int *>(&tile[1]);
}
}
