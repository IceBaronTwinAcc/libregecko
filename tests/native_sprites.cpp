#include "gex/engine/native_draw_cache.h"
#include "gex/engine/tile_packet_links.h"
#include "gex/engine/render_commands.h"
#include "gex/engine/unaligned.h"
#ifndef GEX_LEGACY_SPRITE_PROBE
#include "gex/engine/sprite_submit.h"
#include "gex/platform/renderer.h"
#endif

#include <cstdio>
#include <cstdint>
#include <cstdlib>

extern "C" {
#ifdef GEX_LEGACY_SPRITE_PROBE
void graphics_operation_primary(char *, short, short, uintptr_t, uint32_t, uint32_t, short, short);
#endif
ImageCacheEntry texture_map[2];
ImageCacheEntry *gGobTextureCacheEntries = texture_map;
int *gGraphicsGraphicsQueueSpriteDrawPacketsTable;
unsigned short gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag;
}

namespace {
int arena[128];
unsigned used;
unsigned palettes, images;
#ifndef GEX_LEGACY_SPRITE_PROBE
VramPixelEncoding expected_palette_encoding = VramPixelEncoding::little_endian;
#endif
unsigned char palette[8];
DrawCacheEntry cached;
DrawCacheEntry last;

uint32_t packet_word(const int *packet, unsigned index) {
    const auto *bytes = reinterpret_cast<const unsigned char *>(packet + index);
    if (index == 1)
        return uint32_t(bytes[0]) | (uint32_t(bytes[1]) << 8) | (uint32_t(bytes[2]) << 16) | (uint32_t(bytes[3]) << 24);
    if (index & 1)
        return uint32_t(bytes[0]) | (uint32_t(bytes[1]) << 8) | (uint32_t(gex::load_native_u16(bytes + 2)) << 16);
    return uint32_t(gex::load_native_u16(bytes)) | (uint32_t(gex::load_native_u16(bytes + 2)) << 16);
}

#ifndef GEX_LEGACY_SPRITE_PROBE
struct DirectRenderer : gex::RendererBackend {
    gex::SpriteDraw sprite{};
    gex::TexturedQuadDraw quad{};
    unsigned frames = 0, sprites = 0, quads = 0;

    bool upload_vram(Rect16, const void *, VramPixelEncoding) override {
        return true;
    }
    void submit_packet_chain(int) override {
        std::abort();
    }
    int present() override {
        return 1;
    }
    bool uses_direct_submission() const override {
        return true;
    }
    void begin_frame() override {
        ++frames;
    }
    void draw_sprite(const gex::SpriteDraw &draw) override {
        sprite = draw;
        ++sprites;
    }
    void draw_textured_quad(const gex::TexturedQuadDraw &draw) override {
        quad = draw;
        ++quads;
    }
};
#endif
} // namespace

int *reserve_draw_words(unsigned words) {
    if (words > sizeof(arena) / sizeof(arena[0]) - used)
        std::abort();
    auto *result = arena + used;
    used += words;
    return result;
}

int tile_packet_link(const void *packet) {
    return static_cast<const int *>(packet) - arena;
}

extern "C" uint32_t graphics_resolve_sprite_modulation_color(uint32_t color) {
    return color;
}
extern "C" unsigned short select_tile_clean_one(void *selector
#ifndef GEX_LEGACY_SPRITE_PROBE
                                                ,
                                                VramPixelEncoding encoding
#endif
) {
    if (selector != palette + 4)
        std::abort();
#ifndef GEX_LEGACY_SPRITE_PROBE
    if (encoding != expected_palette_encoding)
        std::abort();
#endif
    ++palettes;
    return 0x1357;
}
extern "C" DrawCacheEntry *image_clean_one(unsigned char *) {
    ++images;
    return &cached;
}
extern "C" DrawCacheEntry *image_operation(unsigned char *) {
    ++images;
    return &last;
}
extern "C" void tiles_set_packet_vram_offset(void *packet, int, int, unsigned int material) {
    auto &mode = *static_cast<gex::DrawModeCommand *>(packet);
    mode.mode = material;
    mode.flags = 0;
    mode.opcode = gex::kOpcodeDrawMode;
    mode.reserved = 0;
}

int main() {
    unsigned char bytes[45]{};
    auto *image = bytes + 1;
    image[16] = 0x41;
    gex::write_archive_half(image + 20, 1);
    image[22] = 8;
    image[23] = 5;
    gex::write_archive_half(image + 24, 0xfffe);
    gex::write_archive_half(image + 26, 3);
    texture_map[0].id = 0x07040101;
    cached.clut = 0x101;
    cached.field12 = 4;
    cached.field13 = 7;
    const uint32_t coordinates[4][4] = {
        {0x00150007, 0, 0, 0},
        {0x000f0007, 0x000f000f, 0x000a0007, 0x000a000f},
        {0x0015000b, 0x00150003, 0x001a000b, 0x001a0003},
        {0x000f000b, 0x000f0003, 0x000a000b, 0x000a0003},
    };
    const uint32_t flags[]{0, 0x40000000, 0x80000000, 0xc0000000};
    bool ok = true;
    for (unsigned pass = 0; pass < 5; ++pass) {
        const auto mode = pass % 4;
        image[16] = pass == 4 ? 1 : 0x41;
        used = palettes = images = 0;
        int head = 0;
        gGraphicsGraphicsQueueSpriteDrawPacketsTable = &head;
        gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag = 0x101;
#ifdef GEX_LEGACY_SPRITE_PROBE
        const auto selector = reinterpret_cast<uintptr_t>(palette + 4);
#else
        void *selector = palette + 4;
#endif
        graphics_operation_primary(reinterpret_cast<char *>(image), 10, 20, selector, 1, flags[mode], 1, 2
#ifndef GEX_LEGACY_SPRITE_PROBE
                                   ,
                                   VramPixelEncoding::little_endian
#endif
        );
        const auto *packet = arena + head;
        ok &= palettes == 1 && images == (pass == 4 ? 1u : 0u) && used == (mode ? 20u : 10u) &&
              packet == gGraphicsGraphicsQueueSpriteDrawPacketsTable &&
              packet_word(packet, 1) == (mode ? 0x2c000001u : 0x64000001u) &&
              packet_word(packet, 2) == coordinates[mode][0];
        if (mode) {
            ok &= packet_word(packet, 4) == coordinates[mode][1] && packet_word(packet, 6) == coordinates[mode][2] &&
                  packet_word(packet, 8) == coordinates[mode][3] &&
                  packet_word(packet, 3) == (mode == 1   ? 0x13570604u
                                             : mode == 2 ? 0x13570703u
                                                         : 0x13570603u);
        } else {
            ok &= packet_word(packet, 3) == 0x13570704 && packet_word(packet, 4) == 0x00050008;
        }
    }
#ifndef GEX_LEGACY_SPRITE_PROBE
    image[16] = 1;
    gex::write_archive_half(image + 28, 1);
    image[30] = 3;
    image[31] = 2;
    gex::write_archive_half(image + 32, 7);
    gex::write_archive_half(image + 34, 8);
    last = cached;
    last.prev = &cached;
    cached.field12 = 9;
    cached.field13 = 10;
    used = palettes = images = 0;
    int head = 0;
    gGraphicsGraphicsQueueSpriteDrawPacketsTable = &head;
    gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag = 0x101;
    expected_palette_encoding = VramPixelEncoding::native;
    graphics_operation_primary(reinterpret_cast<char *>(image), 10, 20, palette + 4, 1, 0, 1, 2,
                               VramPixelEncoding::native);
    ok &= used == 20 && images == 1 && palettes == 1 && head == 5 && arena[5] == 15 && arena[15] == 0xffffff &&
          packet_word(arena + 5, 3) == 0x13570704 && packet_word(arena + 15, 2) == 0x001a0010 &&
          packet_word(arena + 15, 3) == 0x13570a09 && packet_word(arena + 15, 4) == 0x00020003;

    image[16] = 0x41;
    gex::write_archive_half(image + 28, 0);
    gGraphicsGraphicsQueueSpriteDrawPacketsTable = nullptr;
    used = 0;
    DirectRenderer renderer;
    gex::bind_renderer(&renderer);
    auto draw = [&](uint32_t flags) {
        graphics_operation_primary(reinterpret_cast<char *>(image), 10, 20, palette + 4, 0x80a09070, flags, 1, 2,
                                   VramPixelEncoding::native);
    };
    draw(0);
    draw(0xc0000000u);
    gex::bind_renderer(nullptr);
    ok &= used == 0 && renderer.frames == 1 && renderer.sprites == 1 && renderer.quads == 1;
    ok &= renderer.sprite.x == 7 && renderer.sprite.y == 21 && renderer.sprite.width == 8 &&
          renderer.sprite.height == 5 && renderer.sprite.u == 4 && renderer.sprite.v == 7 &&
          renderer.sprite.tpage == 0x121 && renderer.sprite.clut == 0x1357 && renderer.sprite.blend_mode == 1 &&
          renderer.sprite.semi_transparent && renderer.sprite.textured && renderer.sprite.red == 0x70 &&
          renderer.sprite.green == 0x90 && renderer.sprite.blue == 0xa0 && renderer.sprite.step_dx == 1 &&
          renderer.sprite.step_dy == 2;
    ok &= renderer.quad.x[0] == 11 && renderer.quad.x[3] == 3 && renderer.quad.y[0] == 15 && renderer.quad.y[3] == 10 &&
          renderer.quad.u[0] == 4 && renderer.quad.u[3] == 12 && renderer.quad.v[0] == 7 && renderer.quad.v[3] == 12 &&
          renderer.quad.tpage == 0x121 && renderer.quad.clut == 0x1357 && renderer.quad.semi_transparent &&
          renderer.quad.step_dx == 1 && renderer.quad.step_dy == 2;
#endif
    if (!ok)
        std::fputs("sprite packet geometry, UVs, palette or native cache traversal differs\n", stderr);
    return ok ? 0 : 1;
}
