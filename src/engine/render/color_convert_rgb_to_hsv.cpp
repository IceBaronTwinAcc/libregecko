// VC4 orders commutative operands/registers by internal symbol numbering,

#include "gex/engine/color_hsv.h"
extern "C" {
void color_convert_rgb_to_hsv(ColourHSV *color) {
    int32_t r;
    int32_t g;
    int32_t b;
    int32_t max;
    int32_t min;
    int32_t delta;
    int32_t saturation;
    int32_t hue;
    int32_t redOffset;
    int32_t greenOffset;
    int32_t blueOffset;
    r = color->r;
    if (r >= 0) {
        if (r >= 255)
            r = 255;
    } else
        r = 0;
    g = color->g;
    if (g >= 0) {
        if (g >= 255)
            g = 255;
    } else
        g = 0;
    b = color->b;
    if (b >= 0) {
        if (b >= 255)
            b = 255;
    } else
        b = 0;
    max = b > g ? b : g;
    max = max > r ? max : r;
    min = b < g ? b : g;
    min = min < r ? min : r;
    delta = max - min;
    if (max)
        saturation = delta * 255 / max;
    else
        saturation = 0;
    if (saturation) {
        redOffset = ((max - r) << 8) / delta;
        greenOffset = ((max - g) << 8) / delta;
        blueOffset = ((max - b) << 8) / delta;
        if (max == r)
            hue = min == g ? blueOffset + 0x500 : 0x100 - greenOffset;
        else if (max == g)
            hue = min == b ? redOffset + 0x100 : 0x300 - blueOffset;
        else
            hue = min == r ? greenOffset + 0x300 : 0x500 - redOffset;
        hue = hue * 360 / 0x600;
    } else
        hue = color->h;
    color->h = hue;
    color->v = max;
    color->s = saturation;
}
}
