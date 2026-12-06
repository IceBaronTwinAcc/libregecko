#include "gex/engine/parallax.h"
#include "gex/engine/fixed_arithmetic.h"
#include "gex/engine/render_api.h"

namespace {
int32_t word(const unsigned char *record, unsigned index) {
    return gex::signed_word_value(gex::archive_word(record + index * 4));
}

void store(unsigned char *record, unsigned index, int32_t value) {
    gex::write_archive_word(record + index * 4, static_cast<uint32_t>(value));
}
} // namespace

extern "C" void PAR_DrawParallax(unsigned char **sectors, unsigned char *parallax, int cameraX, int cameraY) {
    const int viewportLeft = gGraphicsRenderMode;
    const int effectiveCameraX = gex::wrap_subtract(cameraX, (gRenderCameraOffsetX - viewportLeft) << 16);
    const int camera_x_high = gex::arithmetic_shift(effectiveCameraX, 16);
    const int vertical_delta =
        gex::wrap_subtract(gex::arithmetic_shift(cameraY, 16), gex::arithmetic_shift(word(parallax, 3), 16));
    store(parallax, 3, cameraY);
    const int height = word(parallax, 1);
    cameraY = gex::signed_word_value(static_cast<uint32_t>(word(parallax, 4)) % static_cast<uint32_t>(height));
    const int lower_limit = gex::wrap_add(cameraY, 0xf00000);
    const int next_origin = gex::wrap_add(cameraY, height);
    const int upper_limit = gex::wrap_add(next_origin, 0xf00000);
    int vertical_origin = 0;

    for (const auto *slot = parallax + 0x18; gex::archive_word(slot); slot += 4) {
        auto *layer = LINK_RESOLVE(sectors, gex::archive_word(slot));
        const auto tile_at = [&](int index) {
            return LINK_RESOLVE(sectors, gex::archive_word(layer + 0x30 + index * 4));
        };
        const int vertical_step = gex::wrap_add(gex::wrap_multiply(word(layer, 5), vertical_delta), word(layer, 7));
        int top = gex::wrap_subtract(word(layer, 2), vertical_step);
        int bottom = gex::wrap_subtract(word(layer, 3), vertical_step);
        while (top < 0) {
            top = gex::wrap_add(top, height);
            bottom = gex::wrap_add(bottom, height);
        }
        while (top >= height) {
            top = gex::wrap_subtract(top, height);
            bottom = gex::wrap_subtract(bottom, height);
        }
        store(layer, 2, top);
        store(layer, 3, bottom);

        bool visible = false;
        if (bottom >= cameraY && top <= lower_limit) {
            vertical_origin = cameraY;
            visible = true;
        } else if (bottom >= next_origin && top <= upper_limit) {
            vertical_origin = gex::wrap_subtract(cameraY, height);
            visible = true;
        }
        // The recovered routine updates scroll history even for invisible layers.
        gBackgroundPaletteBlendEnd = gex::signed_half_value(static_cast<uint16_t>(
            gex::arithmetic_shift(gex::wrap_add(gex::wrap_subtract(top, word(layer, 9)), vertical_origin), 17)));
        store(layer, 9, gex::wrap_add(top, vertical_origin));
        if (!visible)
            continue;

        const int old_camera_x = word(layer, 8);
        store(layer, 8, effectiveCameraX);
        const int horizontal_step = gex::wrap_add(
            gex::wrap_multiply(word(layer, 4),
                               gex::wrap_subtract(camera_x_high, gex::arithmetic_shift(old_camera_x, 16))),
            word(layer, 6));
        int offset = gex::wrap_add(word(layer, 1), horizontal_step);
        store(layer, 1, offset);
        gBackgroundPaletteBlendStart = gex::signed_half_value(
            static_cast<uint16_t>(gex::arithmetic_shift(gex::wrap_subtract(0, horizontal_step), 17)));
        int tile_index = word(layer, 10);
        const int last_tile = word(layer, 11);
        while (offset < 0) {
            tile_index = tile_index == 0 ? last_tile : tile_index - 1;
            store(layer, 10, tile_index);
            offset = gex::wrap_add(offset, word(tile_at(tile_index), 6));
            store(layer, 1, offset);
        }
        for (;;) {
            const int width = word(tile_at(tile_index), 6);
            if (width > offset)
                break;
            offset -= width;
            tile_index = tile_index == last_tile ? 0 : tile_index + 1;
            store(layer, 10, tile_index);
            store(layer, 1, offset);
        }
        const int viewportLeftFixed = viewportLeft << 16;
        const int viewportRightFixed = (gGraphicsViewportWidth > 0 ? gGraphicsViewportWidth : 320) << 16;
        int draw_x = gex::wrap_subtract(viewportLeftFixed, offset);
        int draw_tile_index = tile_index;
        while (draw_x > viewportLeftFixed) {
            draw_tile_index = draw_tile_index == 0 ? last_tile : draw_tile_index - 1;
            const int prev_width = word(tile_at(draw_tile_index), 6);
            if (prev_width <= 0)
                break;
            draw_x = gex::wrap_subtract(draw_x, prev_width);
        }
        int animate_index = draw_tile_index;
        const int layer_y = gex::wrap_add(vertical_origin, top);
        do {
            auto *tile = tile_at(draw_tile_index);
            if (animate_index >= 0) {
                int elapsed = gex::wrap_add(word(tile, 8), word(tile, 7));
                if (elapsed > 0x10000) {
                    elapsed -= 0x10000;
                    store(tile, 3, gex::wrap_add(word(tile, 3), 1));
                }
                store(tile, 8, elapsed);
            }
            const auto *glob = LINK_RESOLVE(sectors, gex::archive_word(tile + 4));
            background_draw_visible_parts(tile, glob, gex::wrap_add(word(tile, 4), draw_x),
                                          gex::wrap_add(layer_y, word(tile, 5)));
            draw_x = gex::wrap_add(draw_x, word(tile, 6));
            draw_tile_index = draw_tile_index + 1 > last_tile ? 0 : draw_tile_index + 1;
            if (animate_index == draw_tile_index)
                animate_index = -1;
        } while (draw_x < viewportRightFixed);
    }
}
