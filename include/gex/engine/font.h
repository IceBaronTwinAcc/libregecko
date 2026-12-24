#pragma once

#include "gex/engine/archive_file.h"

struct GexFont {
    void *graphics;
    unsigned char *data;
    unsigned char first;
    unsigned char last;
    int spacing;
};

struct GexGlyph {
    short u, v, w, h;
};

inline GexGlyph gex_font_glyph(const GexFont &font, unsigned index) {
    const auto *data = font.data + 0x24 + index * 8;
    return {static_cast<short>(gex::archive_half(data)), static_cast<short>(gex::archive_half(data + 2)),
            static_cast<short>(gex::archive_half(data + 4)), static_cast<short>(gex::archive_half(data + 6))};
}
