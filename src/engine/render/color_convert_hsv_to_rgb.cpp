#include "gex/engine/color_hsv.h"
extern "C" void color_convert_hsv_to_rgb(ColourHSV *color) {
    int32_t hue = color->h;
    if (hue >= 0) {
        if (hue > 0x167)
            hue -= 0x168;
    } else {
        hue += 0x168;
    }

    int32_t red = color->s;
    if (red >= 0) {
        if (red > 0xfe)
            red = 0xff;
    } else {
        red = 0;
    }

    int32_t value = color->v;
    if (value >= 0) {
        if (value > 0xfe)
            value = 0xff;
    } else {
        value = 0;
    }

    int32_t hueFraction = ((hue * 0xff) % 0x3bc4) / 0x3c;
    int32_t pChannel = ((0xff - red) * value) / 0xff;
    int32_t green = (((red * hueFraction) / -0xff + 0xff) * value) / 0xff;
    int32_t tChannel = ((((hueFraction + -0xff) * red) / 0xff + 0xff) * value) / 0xff;
    red = green;
    hueFraction = green;
    switch ((hue * 0xff) / 0x3bc4) {
    case 0:
        red = value;
        hueFraction = pChannel;
        green = tChannel;
        break;
    case 1:
        hueFraction = pChannel;
        green = value;
        break;
    case 2:
        red = pChannel;
        hueFraction = tChannel;
        green = value;
        break;
    case 3:
        red = pChannel;
        hueFraction = value;
        break;
    case 4:
        red = tChannel;
        hueFraction = value;
        green = pChannel;
        break;
    case 5:
        red = value;
        green = pChannel;
    }
    color->r = red;
    color->g = green;
    color->b = hueFraction;
}