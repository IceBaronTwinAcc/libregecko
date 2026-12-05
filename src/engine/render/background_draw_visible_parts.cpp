#include "gex/engine/render_api.h"
#include "gex/engine/parallax.h"
#include "gex/engine/fixed_arithmetic.h"
#include "gex/engine/sprite_submit.h"
#include "gex/engine/glob_runtime.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"

extern "C" {
void assert_fail(const char *, ...);
}

namespace {
int32_t signed_word(const unsigned char *field) {
    return gex::signed_word_value(gex::archive_word(field));
}
} // namespace

extern "C" void background_draw_visible_parts(unsigned char *tile, const unsigned char *glob, int x, int y) {
    const int group = signed_word(tile + 8);
    const int index = signed_word(tile + 12);
    if (group < 0 || index < 0)
        return;
    auto *runtime = gex::find_glob(glob);
    auto *frame = gex::glob_frame(runtime, group, index);
    if (!frame) {
        frame = gex::glob_frame(runtime, group, 0);
        gex::write_archive_word(tile + 12, 0);
    }
    if (!frame) {
        assert_fail("Missing GLOB default frame");
        gex_debug_break();
        return;
    }
    x = gex::signed_word_value(static_cast<uint32_t>(x) & 0xffff0000u);
    y = gex::signed_word_value(static_cast<uint32_t>(y) & 0xffff0000u);
    for (auto **slot = frame->extras; slot && *slot; ++slot) {
        const auto *part = *slot;
        auto *image = part->image;
        if (!image) {
            assert_fail("Missing GLOB image");
            gex_debug_break();
            return;
        }
        if (!gex::archive_half(image + 0x14))
            continue;
        const auto part_flags = part->flags;
        const auto object_flags = gex::archive_word(tile);
        const auto flags = object_flags ^ part_flags;
        const int width = signed_word(image);
        const int height = signed_word(image + 4);
        const auto offset = part->offset;
        const int offset_y = gex::signed_word_value(offset << 16);
        const int offset_x = gex::signed_word_value(offset & 0xffff0000u);
        int px =
            (part_flags & 0x80000000u) ? gex::wrap_subtract(width, signed_word(image + 8)) : signed_word(image + 8);
        px = (object_flags & 0x80000000u) ? gex::wrap_subtract(gex::wrap_subtract(x, px), offset_x)
                                          : gex::wrap_add(gex::wrap_add(px, offset_x), x);
        const int viewportLeftFixed = gGraphicsRenderMode << 16;
        const int viewportRightFixed = (gGraphicsViewportWidth > 0 ? gGraphicsViewportWidth : 320) << 16;
        if (flags & 0x80000000u) {
            if (px < viewportLeftFixed || gex::wrap_subtract(px, width) >= viewportRightFixed)
                continue;
        } else if (gex::wrap_add(width, px) < viewportLeftFixed || px >= viewportRightFixed)
            continue;
        int py =
            (part_flags & 0x40000000u) ? gex::wrap_subtract(height, signed_word(image + 12)) : signed_word(image + 12);
        py = (object_flags & 0x40000000u) ? gex::wrap_subtract(gex::wrap_subtract(y, py), offset_y)
                                          : gex::wrap_add(gex::wrap_add(py, offset_y), y);
        if (flags & 0x40000000u) {
            if (py < 0 || gex::wrap_subtract(py, height) >= 0xf00000)
                continue;
        } else if (gex::wrap_add(height, py) < 0 || py >= 0xf00000)
            continue;
        graphics_operation_primary(reinterpret_cast<char *>(image),
                                   gex::signed_half_value(static_cast<uint16_t>(gex::arithmetic_shift(px, 16))),
                                   gex::signed_half_value(static_cast<uint16_t>(gex::arithmetic_shift(py, 16))),
                                   part->palette, part->color, flags, gBackgroundPaletteBlendStart,
                                   gBackgroundPaletteBlendEnd, VramPixelEncoding::little_endian);
    }
}
