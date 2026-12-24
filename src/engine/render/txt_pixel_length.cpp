#include "gex/engine/font.h"
#include "gex/engine/render_api.h"

extern "C" int TXT_PixelLength(char *text) {
    auto *font = static_cast<GexFont *>(gGraphicsTxtStateFlag);
    int pixelLength = 0;
    if (*text != 0) {
        do {
            int characterCode = *text++;
            if ((unsigned)characterCode >= font->first) {
                if ((unsigned)characterCode <= font->last) {
                    pixelLength += gex_font_glyph(*font, characterCode - font->first).w + font->spacing;
                }
            }
        } while (*text != 0);
    }
    return pixelLength << 16;
}
