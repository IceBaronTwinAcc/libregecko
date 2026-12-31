#include "object_processor.h"
#include "object_kernel.h"

#include <algorithm>
#include <cstring>

namespace gex::jaguar {
namespace {
std::uint16_t vram(const JaguarTexturePage *pages, unsigned x, unsigned y) {
    const auto &page = pages[((y & 511) >> 4) * JAG_PAGE_COLUMNS + ((x & 1023) >> 3)];
    if (!page.words)
        return 0;
    const auto *source = page.words + (y & 15) * page.stride + (x & 7);
    if (page.flags & JAG_ROM_TEXTURE) {
        const auto *bytes = reinterpret_cast<const std::uint8_t *>(source);
        return std::uint16_t(bytes[0] | (unsigned(bytes[1]) << 8));
    }
    return page.flags & JAG_NATIVE_TEXTURE ? jag_native_word(*source) : *source;
}

unsigned component(unsigned value, unsigned gain) {
    return std::min(value * gain >> 7, 31u);
}
} // namespace

bool native_bitmap(const JaguarDraw &draw, const JaguarTexturePage *pages, const Cartridge &rom, NativeBitmap &bitmap,
                   unsigned *rejection) {
    auto reject = [&](unsigned reason) {
        if (rejection)
            *rejection = reason;
        return false;
    };
    if (draw.flags != JAG_TEXTURED || draw.opacity != 255 || ((draw.tpage >> 7) & 3) || draw.du_dx != 65536 ||
        draw.dv_dy != 65536 || draw.dv_dx || draw.du_dy || draw.width <= 0 || draw.height <= 0 || draw.width % 16)
        return reject(1);
    const unsigned u = (std::uint32_t(draw.u) >> 16) & 255, v = (std::uint32_t(draw.v) >> 16) & 255;
    if (u % 16 || u + draw.width > 256 || v + draw.height > 256)
        return reject(2);
    const unsigned x = (draw.tpage & 15) * 64 + u / 4, y = (draw.tpage & 16) * 16 + v;
    const auto &first = pages[(y >> 4) * JAG_PAGE_COLUMNS + (x >> 3)];
    if (!first.words || !(first.flags & (JAG_ROM_TEXTURE | JAG_NATIVE_TEXTURE)) || first.stride % 4)
        return reject(3);
    const auto *source = first.words + (y & 15) * first.stride + (x & 7);
    for (unsigned row = 0; row < unsigned(draw.height);) {
        for (unsigned column = 0; column < unsigned(draw.width) / 4;) {
            const auto &page = pages[((y + row) >> 4) * JAG_PAGE_COLUMNS + ((x + column) >> 3)];
            if (!page.words || page.flags != first.flags || page.stride != first.stride ||
                page.words + ((y + row) & 15) * page.stride + ((x + column) & 7) !=
                    source + row * first.stride + column)
                return reject(4);
            column += std::min(8 - ((x + column) & 7), unsigned(draw.width) / 4 - column);
        }
        row += std::min(16 - ((y + row) & 15), unsigned(draw.height) - row);
    }
    const auto length = ((draw.height - 1) * first.stride + draw.width / 4) * 2u;
    const auto *converted =
        first.flags & JAG_ROM_TEXTURE ? rom.native4(source, length) : reinterpret_cast<const std::uint8_t *>(source);
    if (!converted || (reinterpret_cast<std::uintptr_t>(converted) & 7))
        return reject(5);
    for (unsigned i = 0; i < 16; ++i) {
        const auto pixel = vram(pages, (draw.clut & 63) * 16 + i, draw.clut >> 6);
        if (i == 0)
            bitmap.transparent = pixel == 0;
        else if (pixel == 0)
            return reject(7);
        const unsigned r = component(pixel & 31, draw.red), g = component((pixel >> 5) & 31, draw.green),
                       b = component((pixel >> 10) & 31, draw.blue);
        bitmap.colors[i] = static_cast<std::uint16_t>((r << 11) | (b << 6) | (g << 1) | (g >> 4));
    }
    bitmap.pixels = converted;
    bitmap.stride = first.stride / 4;
    bitmap.left_pad = bitmap.right_pad = 0;
    return true;
}

void finish_objects(ObjectFrame &frame) {
    frame.count = jag_finish_objects(frame.objects, frame.first, frame.count, nullptr);
}
} // namespace gex::jaguar
