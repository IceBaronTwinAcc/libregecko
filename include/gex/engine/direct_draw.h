#pragma once

#include "gex/engine/unaligned.h"
#include "gex/engine/native_draw_cache.h"
#include "gex/platform/renderer.h"

namespace gex {

struct DirectTextureCursor {
    const ImageCacheEntry *tile = nullptr;
    const DrawCacheEntry *image = nullptr;
    uint16_t u0{0}, v0{0}, u1{0}, v1{0};

    void write_quad_texture(void *payload, uint8_t width, uint8_t height, uint32_t color) {
        uint16_t tpage;
        uint8_t u, v;
        if (tile) {
            const auto id = static_cast<uint32_t>(tile++->id);
            tpage = static_cast<uint16_t>(id);
            u = static_cast<uint8_t>(id >> 16);
            v = static_cast<uint8_t>(id >> 24);
        } else {
            tpage = image->clut;
            u = image->field12;
            v = image->field13;
            image = image->prev;
        }
        if (!(color & 1))
            tpage |= 0x20;
        u0 = u;
        v0 = v;
        u1 = static_cast<uint16_t>(u + width);
        v1 = static_cast<uint16_t>(v + height);
        auto *bytes = static_cast<uint8_t *>(payload);
        store_native_u16(bytes + 22, tpage);
        bytes[12] = bytes[28] = u;
        bytes[13] = bytes[21] = v;
        bytes[20] = bytes[36] = static_cast<uint8_t>(u + width - 1);
        bytes[29] = bytes[37] = static_cast<uint8_t>(v + height - 1);
    }
};

// Adapt shared quad geometry in stack scratch storage without allocating or linking a draw packet.
inline void draw_quad_payload(const void *payload, uint32_t color, int offset_x = 0, int offset_y = 0,
                              const DirectTextureCursor *cursor = nullptr, uint8_t opacity = 255) {
    const auto *bytes = static_cast<const uint8_t *>(payload);
    TexturedQuadDraw draw{};
    for (unsigned i = 0; i < 4; ++i) {
        const auto *vertex = bytes + 8 + i * 8;
        draw.x[i] = static_cast<int16_t>(static_cast<int16_t>(load_native_u16(vertex)) - offset_x);
        draw.y[i] = static_cast<int16_t>(static_cast<int16_t>(load_native_u16(vertex + 2)) - offset_y);
        draw.u[i] = vertex[4];
        draw.v[i] = vertex[5];
    }
    if (cursor) {
        draw.continuous_uv = true;
        draw.u[0] = draw.u[2] = cursor->u0;
        draw.u[1] = draw.u[3] = cursor->u1;
        draw.v[0] = draw.v[1] = cursor->v0;
        draw.v[2] = draw.v[3] = cursor->v1;
    }
    draw.tpage = load_native_u16(bytes + 22);
    draw.clut = load_native_u16(bytes + 14);
    draw.red = static_cast<uint8_t>(color);
    draw.green = static_cast<uint8_t>(color >> 8);
    draw.blue = static_cast<uint8_t>(color >> 16);
    draw.blend_mode = static_cast<uint8_t>((draw.tpage >> 5) & 3);
    draw.semi_transparent = (color & 0x02000000u) != 0;
    draw.step_dx = static_cast<int16_t>(offset_x);
    draw.step_dy = static_cast<int16_t>(offset_y);
    draw.opacity = opacity;
    gex_renderer_draw_textured_quad(&draw);
}

} // namespace gex
