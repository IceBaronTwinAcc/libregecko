#pragma once

#include <stdint.h>

struct ColourHSV {
    int32_t r, g, b;
    int32_t h, s, v;
};

extern "C" {
void color_convert_rgb_to_hsv(ColourHSV *);
void color_convert_hsv_to_rgb(ColourHSV *);
void AdjustPlut(void *packedSource, void *nativeDestination, int32_t, int32_t, int32_t);
}
