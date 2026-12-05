#include "gex/engine/render_api.h"
#include "gex/engine/sprite_submit.h"
#include "gex/engine/native_draw_cache.h"
#include "gex/engine/tile_packet_links.h"
#include "gex/engine/palette_source.h"
#include "gex/engine/image_cache.h"
#include "gex/platform/renderer.h"

extern "C" {

DrawCacheEntry *image_clean_one(unsigned char *);
DrawCacheEntry *image_operation(unsigned char *);
uint32_t graphics_resolve_sprite_modulation_color(uint32_t);
void tiles_set_packet_vram_offset(void *, int, int, unsigned int);
}

namespace {
uint32_t pair(int32_t low, int32_t high) {
    return static_cast<uint16_t>(low) | (static_cast<uint32_t>(static_cast<uint16_t>(high)) << 16);
}

void word(int *packet, unsigned index, uint32_t value) {
    __builtin_memcpy(packet + index, &value, sizeof(value));
}

uint32_t word(const int *packet, unsigned index) {
    uint32_t value;
    __builtin_memcpy(&value, packet + index, sizeof(value));
    return value;
}

void offset_coordinates(int *packet, unsigned index, int16_t x, int16_t y) {
    const auto value = word(packet, index);
    word(packet, index,
         pair(gex::signed_half_value(static_cast<uint16_t>(value)) - x,
              gex::signed_half_value(static_cast<uint16_t>(value >> 16)) - y));
}
} // namespace

extern "C" void graphics_operation_primary(char *spriteData, int16_t originX, int16_t originY, void *palette,
                                           uint32_t color, uint32_t flags, int16_t xOffset, int16_t yOffset,
                                           VramPixelEncoding paletteEncoding) {
    auto *image = reinterpret_cast<unsigned char *>(spriteData);
    const unsigned mode = image[16] & 3;
    const bool table = (image[16] & 0x40) != 0;
    ImageCacheEntry *tile = nullptr;
    DrawCacheEntry *cached = nullptr;
    if (table)
        tile = gGobTextureCacheEntries + gex::signed_half_value(gex::archive_half(image + 18));
    else
        cached = gex::archive_half(image + 28) ? image_operation(image) : image_clean_one(image);
    const uint16_t clut = mode == 2 ? 0 : select_tile_clean_one(palette, paletteEncoding);
    const uint32_t modulated = graphics_resolve_sprite_modulation_color(color) & 0xffffffu;
    const bool quad = (flags & 0xc0000000u) != 0;
    const uint32_t opcode = quad ? ((color & 0x8080u) ? 0x2eu : 0x2cu) : ((color & 0x8080u) ? 0x66u : 0x64u);
    const bool direct = gex_renderer_uses_direct_submission();
    for (const auto *record = image + 20; gex::archive_half(record); record += 8) {
        uint8_t width = record[2], height = record[3];
        const int32_t x = gex::signed_half_value(gex::archive_half(record + 4));
        const int32_t y = gex::signed_half_value(gex::archive_half(record + 6));
        uint16_t material;
        uint8_t u, v;
        if (table) {
            material = static_cast<uint16_t>(tile->id);
            u = static_cast<uint8_t>(tile->id >> 16);
            v = static_cast<uint8_t>(tile->id >> 24);
            ++tile;
        } else {
            material = cached->clut;
            u = cached->field12;
            v = cached->field13;
            cached = cached->prev;
        }
        if (!(color & 1))
            material |= 0x20;
        if (direct && !quad) {
            const gex::SpriteDraw draw{static_cast<int16_t>(x + originX - xOffset),
                                       static_cast<int16_t>(y + originY - yOffset),
                                       width,
                                       height,
                                       u,
                                       v,
                                       material,
                                       clut,
                                       static_cast<uint8_t>(modulated),
                                       static_cast<uint8_t>(modulated >> 8),
                                       static_cast<uint8_t>(modulated >> 16),
                                       static_cast<uint8_t>((material >> 5) & 3),
                                       (opcode & 2) != 0,
                                       true,
                                       xOffset,
                                       yOffset};
            gex_renderer_draw_sprite(&draw);
            continue;
        }
        int *packet = nullptr;
        if (!direct) {
            packet = reserve_draw_words(quad ? 20 : 10);
            for (unsigned i = 0; i < (quad ? 10u : 5u); ++i)
                word(packet, i, 0);
            word(packet, 0, 0xffffff);
            word(packet, 1, modulated | (opcode << 24));
        }
        if (!quad) {
            word(packet, 2, pair(x + originX, y + originY));
            word(packet, 3, pair(u | (v << 8), clut));
            word(packet, 4, pair(width, height));
            auto *software = packet + 5;
            __builtin_memcpy(software, packet, 5 * sizeof(*packet));
            offset_coordinates(software, 2, xOffset, yOffset);
            if (material == gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag) {
                *gGraphicsGraphicsQueueSpriteDrawPacketsTable = tile_packet_link(software);
            } else {
                auto *change = reserve_draw_words(6);
                gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag = material;
                tiles_set_packet_vram_offset(change, 0, 1, material);
                change[4] = change[1];
                change[5] = change[2];
                change[3] = tile_packet_link(software);
                *gGraphicsGraphicsQueueSpriteDrawPacketsTable = tile_packet_link(change + 3);
            }
            gGraphicsGraphicsQueueSpriteDrawPacketsTable = software;
            continue;
        }
        const bool flipX = (flags & 0x80000000u) != 0;
        const bool flipY = (flags & 0x40000000u) != 0;
        const int32_t left = flipX ? originX - x : originX + x;
        const int32_t top = flipY ? originY - y : originY + y;
        const int32_t right = flipX ? left - width : left + width;
        const int32_t bottom = flipY ? top - height : top + height;
        if (direct) {
            // Hardware renderers interpolate exact continuous UVs; skip the PS1 integer-rasterizer --u/--v quirk.
            const auto x0 = static_cast<int16_t>(left - xOffset);
            const auto x1 = static_cast<int16_t>(right - xOffset);
            const auto y0 = static_cast<int16_t>(top - yOffset);
            const auto y1 = static_cast<int16_t>(bottom - yOffset);
            const auto u0 = static_cast<uint16_t>(u);
            const auto v0 = static_cast<uint16_t>(v);
            const auto u1 = static_cast<uint16_t>(static_cast<unsigned>(u) + width);
            const auto v1 = static_cast<uint16_t>(static_cast<unsigned>(v) + height);
            const gex::TexturedQuadDraw draw{{x0, x1, x0, x1},
                                             {y0, y0, y1, y1},
                                             {u0, u1, u0, u1},
                                             {v0, v0, v1, v1},
                                             material,
                                             clut,
                                             static_cast<uint8_t>(modulated),
                                             static_cast<uint8_t>(modulated >> 8),
                                             static_cast<uint8_t>(modulated >> 16),
                                             static_cast<uint8_t>((material >> 5) & 3),
                                             (opcode & 2) != 0,
                                             xOffset,
                                             yOffset};
            gex_renderer_draw_textured_quad(&draw);
            continue;
        }
        if (flipY) {
            if (!v)
                --height;
            else
                --v;
        } else if (static_cast<unsigned>(v) + height == 0x100) {
            --height;
        }
        if (flipX) {
            if (!u) {
                if (mode != 1)
                    --width;
                else {
                    --material;
                    u = 0x7f;
                }
            } else
                --u;
        } else if (static_cast<unsigned>(u) + width == 0x100) {
            --width;
        }
        const uint8_t rightU = static_cast<uint8_t>(u + width);
        const uint8_t bottomV = static_cast<uint8_t>(v + height);
        word(packet, 2, pair(left, top));
        word(packet, 4, pair(right, top));
        word(packet, 6, pair(left, bottom));
        word(packet, 8, pair(right, bottom));
        word(packet, 3, pair(u | (v << 8), clut));
        word(packet, 5, pair(rightU | (v << 8), material));
        word(packet, 7, u | (bottomV << 8));
        word(packet, 9, rightU | (bottomV << 8));
        auto *software = packet + 10;
        __builtin_memcpy(software, packet, 10 * sizeof(*packet));
        for (unsigned index = 2; index <= 8; index += 2)
            offset_coordinates(software, index, xOffset, yOffset);
        *gGraphicsGraphicsQueueSpriteDrawPacketsTable = tile_packet_link(software);
        gGraphicsGraphicsQueueSpriteDrawPacketsTable = software;
        gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag = material;
    }
}
