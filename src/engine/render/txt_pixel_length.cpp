struct GlyphWidthMetric {
    short width;
    char pad[6];
};

struct FontData {
    char pad[0x28];
    GlyphWidthMetric glyphs[1];
};

#include "gex/engine/font.h"
#include "gex/engine/render_api.h"
struct FontUnused {
    int field_0;
    FontData *glyphData;
    unsigned char firstChar;
    unsigned char lastChar;
    char pad[6];
    int spacing;
};

extern "C" int TXT_PixelLength(char *text) {
    auto *font = static_cast<GexFont *>(gGraphicsTxtStateFlag);
    int pixelLength = 0;
    if (*text != 0) {
        do {
            int characterCode = *text++;
            if ((unsigned)characterCode >= font->first) {
                if ((unsigned)characterCode <= font->last) {
                    pixelLength += reinterpret_cast<FontData *>(font->data)->glyphs[characterCode - font->first].width +
                                   font->spacing;
                }
            }
        } while (*text != 0);
    }
    return pixelLength << 16;
}
