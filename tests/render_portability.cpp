#include "gex/engine/font.h"
#include "gex/engine/graphics_storage.h"
#include "gex/engine/render_api.h"
#include "gex/engine/render_commands.h"
#include "gex/engine/vram_uploads.h"
#include "gex/engine/vram_pixels.h"
#include "gex/game/globals.h"

#include <algorithm>
#include <array>
#include <cstdio>

extern "C" {
int graphics_init_vram_and_modulation_table();
void inner_graphics_tiles(void *);
void graphics_generate_tv_static();
extern uint32_t *gGraphicsFrameBufferPointers[3];
extern uint32_t gGraphicsViewportCount;
}

int main() {
    bool ok = graphics_init_vram_and_modulation_table() != 0;
    const uint16_t indexed_words[]{0x4321, 0x8765};
    const auto *indexed_page = reinterpret_cast<const unsigned char *>(indexed_words + 1);
    ok &= gex::vram_byte(indexed_page, -1) == 0x43 && gex::vram_byte(indexed_page, 0) == 0x65;
    gFramebufferPtr = gex::framebuffer.data();
    gGraphicsRenderMode = gGraphicsTilePixelSize = 0;
    gGraphicsViewportWidth = gGraphicsFramebufferWidth = 320;
    gGraphicsViewportHeight = gGraphicsFramebufferHeight = 224;
    constexpr unsigned pitch = gex::vram_pitch, palette_offset = 480 * pitch;
    for (unsigned index = 0; index < 256; ++index)
        gex::vram[palette_offset + index] = index;
    const unsigned char pixels[]{0x21, 0x43, 0x65, 0x87};
    for (short row = 0; row < 4; ++row)
        upload_packed_texture_pixels({256, row, 2, 1}, pixels);

    for (unsigned depth : {0u, 1u}) {
        std::fill(gex::framebuffer.begin(), gex::framebuffer.end(), 0x1084);
        gex::DrawModeCommand mode{};
        mode.opcode = gex::kOpcodeDrawMode;
        mode.mode = 4 | (depth << 7);
        inner_graphics_tiles(&mode);
        gex::SpriteCommand sprite{};
        gex::set_packet_color(sprite, 0x64808080);
        sprite.x = 2;
        sprite.y = 3;
        sprite.u = 1;
        sprite.clut = palette_offset / 16;
        sprite.width = 3;
        sprite.height = 1;
        inner_graphics_tiles(&sprite);
        const unsigned expected4[]{2, 3, 4}, expected8[]{0x43, 0x65, 0x87};
        for (unsigned column = 0; column < 3; ++column) {
            const auto actual = gex::framebuffer[3 * pitch + 2 + column];
            const auto expected = depth ? expected8[column] : expected4[column];
            if (actual != expected) {
                std::fprintf(stderr, "indexed depth %u column %u: %04x != %04x\n", depth, column, actual, expected);
                ok = false;
            }
        }
        ok &= gex::framebuffer[3 * pitch + 1] == 0x1084 && gex::framebuffer[3 * pitch + 5] == 0x1084;
        gex::TexturedQuadCommand quad{};
        gex::set_packet_color(quad, 0x2c808080);
        quad.x0 = quad.x2 = 10;
        quad.x1 = quad.x3 = 13;
        quad.y0 = quad.y1 = 10;
        quad.y2 = quad.y3 = 12;
        quad.u0 = quad.u2 = 1;
        quad.u1 = quad.u3 = 4;
        quad.v2 = quad.v3 = 2;
        quad.clut = sprite.clut;
        quad.tpage = mode.mode;
        inner_graphics_tiles(&quad);
        for (unsigned row = 10; row < 12; ++row)
            for (unsigned column = 0; column < 3; ++column) {
                const auto actual = gex::framebuffer[row * pitch + 10 + column];
                const auto expected = depth ? expected8[column] : expected4[column];
                if (actual != expected) {
                    std::fprintf(stderr, "quad depth %u (%u,%u): %04x != %04x\n", depth, column, row, actual, expected);
                    ok = false;
                }
            }
    }

    std::array<unsigned char, 0x24 + 8 + 1> font_bytes{};
    GexFont font{};
    font.data = font_bytes.data() + 1;
    gex::write_archive_half(font.data + 0x24, 0x1234);
    gex::write_archive_half(font.data + 0x26, 0x0056);
    gex::write_archive_half(font.data + 0x28, 17);
    gex::write_archive_half(font.data + 0x2a, 23);
    const auto glyph = gex_font_glyph(font, 0);
    ok &= glyph.u == 0x1234 && glyph.v == 0x56 && glyph.w == 17 && glyph.h == 23;

    uint32_t palette[10]{};
    gGraphicsFrameBufferPointers[0] = palette;
    gGraphicsM1EnterLevelStateFlag = 0;
    gGraphicsViewportCount = 0x1234;
    graphics_generate_tv_static();
    const auto *noise = reinterpret_cast<const unsigned char *>(gGraphicsBackgroundPacketPool);
    ok &= gex::archive_half(noise + 0x1c) == 0x1234;
    ok &= gex::archive_half(noise + 0x1e) == static_cast<uint16_t>((0x1234u * 125) % 0x2aaaab);
    ok &= gex::archive_half(noise + 0x12) == 0xffff;
    return ok ? 0 : 1;
}
