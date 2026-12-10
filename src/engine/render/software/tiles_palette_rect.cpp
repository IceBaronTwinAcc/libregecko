#include "gex/engine/render_api.h"
#include "gex/types.h"
#include "gex/engine/unaligned.h"

extern "C" {

unsigned short *inner_graphics_tiles_most_inner(unsigned char pixelRed, unsigned char pixelGreen,
                                                unsigned char pixelBlue, int paletteIndex, int tileCount) {
    if (pixelRed == 0x80 && pixelGreen == 0x80 && pixelBlue == 0x80)
        return gPaletteDataPtr + (paletteIndex << 4);
    if (gTileRendererUnknownMode == paletteIndex && (pixelRed >> 3) == gTilePixelRedCache &&
        (pixelGreen >> 3) == gTilePixelGreenCache && (pixelBlue >> 3) == gTilePixelBlueCache)
        return gPendingTileDrawEntries;
    gTilePixelRedCache = pixelRed >> 3;
    gTilePixelGreenCache = pixelGreen >> 3;
    gTilePixelBlueCache = pixelBlue >> 3;
    gTileRendererUnknownMode = paletteIndex;
    gTilePixelRedCache <<= 5;
    gTilePixelGreenCache <<= 5;
    gTilePixelBlueCache <<= 5;
    unsigned short *sourcePixels = gPaletteDataPtr + (paletteIndex << 4);
    unsigned short *outputPixels = gPendingTileDrawEntries;
    unsigned short *outputEnd = outputPixels + tileCount;
    do {
        unsigned int pixel = *sourcePixels++;
        unsigned int blue = pixel >> 10;
        unsigned int green = pixel >> 5;
        unsigned int red = pixel & 31;
        unsigned int packedColor = blue & 32;
        blue = (blue & 31) | gTilePixelBlueCache;
        green = (green & 31) | gTilePixelGreenCache;
        red |= gTilePixelRedCache;
        packedColor |= gTileColorQuantizationTable[blue];
        packedColor = (packedColor << 5) | gTileColorQuantizationTable[green];
        packedColor = (packedColor << 5) | gTileColorQuantizationTable[red];
        *outputPixels++ = static_cast<unsigned short>(packedColor);
    } while (outputPixels != outputEnd);
    *outputEnd = 0;
    gTilePixelRedCache >>= 5;
    gTilePixelGreenCache >>= 5;
    gTilePixelBlueCache >>= 5;
    return gPendingTileDrawEntries;
}
}

// --- tiles_rasterize_solid_rectangle ---
namespace {

void rasterize_rect(int x, int y, unsigned int width, int height, int color, int transparency, unsigned int opacity) {

    int right = *static_cast<volatile int *>(&gGraphicsViewportWidth);
    if (x >= right)
        return;
    int left = *static_cast<volatile int *>(&gGraphicsRenderMode);
    if ((int)(width + x) <= left)
        return;
    int bottom = *static_cast<volatile int *>(&gGraphicsViewportHeight);
    if (y >= bottom)
        return;
    int top = *static_cast<volatile int *>(&gGraphicsTilePixelSize);
    if (y + height <= top)
        return;
    if (x < left) {
        width = width + x - left;
        x = left;
    }
    if ((int)(width + x) > right) {
        width = right - x;
    }
    if (y < top) {
        height = height + y - top;
        y = top;
    }
    if (height + y > bottom) {
        height = bottom - y;
    }
    if (height != 0 && width != 0) {
        gTilePixelBufferPointer = gFramebufferPtr + y * 0x400 + x;
        if (opacity != 255) {
            const unsigned inverse = 255 - opacity;
            const unsigned source_r = (color & 31) * opacity;
            const unsigned source_g = ((color >> 5) & 31) * opacity;
            const unsigned source_b = ((color >> 10) & 31) * opacity;
            auto *row = gTilePixelBufferPointer;
            for (int i = 0; i < height; ++i) {
                auto *pixels = row + i * 0x400;
                for (unsigned j = 0; j < width; ++j) {
                    const unsigned dst = pixels[j];
                    const auto mix = [inverse](unsigned source, unsigned target) {
                        return (source + target * inverse + 127) / 255;
                    };
                    pixels[j] = mix(source_r, dst & 31) | (mix(source_g, (dst >> 5) & 31) << 5) |
                                (mix(source_b, (dst >> 10) & 31) << 10);
                }
            }
        } else if (transparency == 0) {
            unsigned int shade = (unsigned int)color << 16;
            shade |= shade >> 16;
            char *row = (char *)gTilePixelBufferPointer;
            int rows = height;
            do {
                char *p = row;
                unsigned int count = width >> 1;
                if (!count) {
                    *(unsigned short *)p = (unsigned short)shade;
                } else if (!(width & 1)) {
                    do {
                        gex::store_native_u32(p, shade);
                        p += 4;
                    } while (--count);
                } else if (x & 1) {
                    *(unsigned short *)p = (unsigned short)shade;
                    p += 2;
                    do {
                        gex::store_native_u32(p, shade);
                        p += 4;
                    } while (--count);
                } else {
                    do {
                        gex::store_native_u32(p, shade);
                        p += 4;
                    } while (--count);
                    *(unsigned short *)p = (unsigned short)shade;
                }
                row += 0x800;
            } while (--rows);
        } else {
            unsigned int shade = (unsigned int)color << 16;
            shade |= shade >> 16;
            shade = (shade >> 1) & 0x3def3defU;
            char *row = (char *)gTilePixelBufferPointer;
            do {
                char *p = row;
                unsigned int count = width >> 1;
                if (!count) {
                    *(unsigned short *)p = (unsigned short)(shade + ((gex::load_native_u16(p) >> 1) & 0x3defU));
                } else if (!(width & 1)) {
                    do {
                        gex::store_native_u32(p, shade + ((gex::load_native_u32(p) >> 1) & 0x3def3defU));
                        p += 4;
                    } while (--count);
                } else if (x & 1) {
                    *(unsigned short *)p = (unsigned short)(shade + ((gex::load_native_u16(p) >> 1) & 0x3defU));
                    p += 2;
                    do {
                        gex::store_native_u32(p, shade + ((gex::load_native_u32(p) >> 1) & 0x3def3defU));
                        p += 4;
                    } while (--count);
                } else {
                    do {
                        gex::store_native_u32(p, shade + ((gex::load_native_u32(p) >> 1) & 0x3def3defU));
                        p += 4;
                    } while (--count);
                    *(unsigned short *)p = (unsigned short)(shade + ((gex::load_native_u16(p) >> 1) & 0x3defU));
                }
                row += 0x800;
            } while (--height);
        }
    }
}
} // namespace

extern "C" void draw_text_background_box(int x, int y, unsigned int width, int height, int color, int transparency) {
    rasterize_rect(x, y, width, height, color, transparency, 255);
}

void rasterize_alpha_rect(int x, int y, unsigned int width, int height, int color, unsigned int opacity) {
    rasterize_rect(x, y, width, height, color, 0, opacity);
}
