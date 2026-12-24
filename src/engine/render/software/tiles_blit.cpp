#include "gex/engine/render_api.h"
#include "gex/types.h"
#include "gex/engine/unaligned.h"
#include "gex/engine/vram_pixels.h"

static bool clip_tile_axis(int &destination, int &source, int &extent, int visibleStart, int visibleEnd,
                           int framebufferExtent) {
    if (extent <= 0 || destination >= visibleEnd)
        return false;
    if (destination < visibleStart) {
        int visibleExtent = destination + extent - visibleStart;
        if (visibleExtent <= 0)
            return false;
        int clippedExtent = extent - visibleExtent;
        destination += clippedExtent;
        source += clippedExtent;
        extent = visibleExtent < framebufferExtent ? visibleExtent : framebufferExtent;
    } else if (destination + extent > visibleEnd) {
        extent = visibleEnd - destination;
    }
    return true;
}

// --- tiles_blit_blended_16bpp_clipped ---
extern "C" void draw_tiles_inner_six(void *command) {
    const auto *commandBytes = (const unsigned char *)command;
    int x = gex::load_native_i16(commandBytes + 8), y = gex::load_native_i16(commandBytes + 10),
        width = gex::load_native_i16(commandBytes + 16), height = gex::load_native_i16(commandBytes + 18);
    gTileSourceX = commandBytes[12];
    gTileSourceY = commandBytes[13];
    gTileDestinationX = x;
    gTileDestinationY = y;
    gTileDrawWidth = width;
    gTileDrawHeight = height;
    if (width <= 0 || height <= 0 || x >= gGraphicsViewportWidth)
        return;
    if (!clip_tile_axis(gTileDestinationX, gTileSourceX, gTileDrawWidth, gGraphicsRenderMode, gGraphicsViewportWidth,
                        gGraphicsFramebufferWidth) ||
        !clip_tile_axis(gTileDestinationY, gTileSourceY, gTileDrawHeight, gGraphicsTilePixelSize,
                        gGraphicsViewportHeight, gGraphicsFramebufferHeight))
        return;
    gGraphicsTilesPointer = 0x800 - gTileDrawWidth * 2;
    for (int row = 0; gTileDrawHeight; ++row, --gTileDrawHeight) {
        short *dst = (short *)((char *)gFramebufferPtr + (gTileDestinationY + row) * 0x800 + gTileDestinationX * 2);
        short *src = (short *)((char *)gTileSourcePalette + ((gTileSourceY + row) * 0x800 + gTileSourceX * 2));
        for (int col = 0; col < gTileDrawWidth; ++col) {
            short sourcePixel = src[col];
            if (sourcePixel < 0)
                dst[col] = (short)(((unsigned short)sourcePixel >> 1 & 0x3def) + ((dst[col] & 0x7bde) >> 1));
            else if (sourcePixel > 0)
                dst[col] = sourcePixel;
        }
    }
}

// --- tiles_blit_blended_4bpp_clipped ---
extern "C" {

unsigned short *inner_graphics_tiles_most_inner(unsigned char, unsigned char, unsigned char, int, int);

void draw_tiles_inner_four(void *command) {
    const auto *bytes = static_cast<const unsigned char *>(command);
    auto &u = gTileSourceX;
    auto &v = gTileSourceY;
    auto &x = gTileDestinationX;
    auto &y = gTileDestinationY;
    auto &width = gTileDrawWidth;
    auto &height = gTileDrawHeight;
    u = bytes[12];
    v = bytes[13];
    x = gex::load_native_i16(bytes + 8);
    y = gex::load_native_i16(bytes + 10);
    width = gex::load_native_i16(bytes + 16);
    height = gex::load_native_i16(bytes + 18);
    gGraphicsTilesTableSlot4 =
        inner_graphics_tiles_most_inner(bytes[4], bytes[5], bytes[6], gex::load_native_u16(bytes + 14), 16);

    if (width <= 0 || height <= 0 || x >= gGraphicsViewportWidth)
        return;
    if (!clip_tile_axis(x, u, width, gGraphicsRenderMode, gGraphicsViewportWidth, gGraphicsFramebufferWidth) ||
        !clip_tile_axis(y, v, height, gGraphicsTilePixelSize, gGraphicsViewportHeight, gGraphicsFramebufferHeight))
        return;

    gGraphicsTilesStateFlagSlot2 = 0x800 - width / 2;
    gGraphicsTilesPointer = 0x800 - (width & ~1) * 2;
    const auto *source = gTileSourcePalette + v * 0x800;
    auto *dest = gFramebufferPtr + y * 0x400 + x;
    do {
        // The original's even/odd span loops all emit consecutive low-then-high nibbles.
        for (int col = 0; col < width; ++col) {
            const int texel = u + col;
            const auto packed = gex::vram_byte(source, texel / 2);
            const auto color = gGraphicsTilesTableSlot4[texel & 1 ? packed >> 4 : packed & 15];
            if (color & 0x8000)
                dest[col] = ((color >> 1) & 0x3def) + ((dest[col] & 0x7bde) >> 1);
            else if (color)
                dest[col] = color;
        }
        source += 0x800;
        dest += 0x400;
    } while (--height);
}
}

// --- tiles_blit_blended_8bpp_clipped ---

extern "C" unsigned short *inner_graphics_tiles_most_inner(unsigned char, unsigned char, unsigned char, int, int);
extern "C" void draw_tiles_inner_five(void *commandPacket) {
    unsigned char *commandBytes = (unsigned char *)commandPacket;
    gTileSourceX = commandBytes[0xc];
    gTileSourceY = commandBytes[0xd];
    gTileDestinationX = gex::load_native_i16(commandBytes + 8);
    gTileDestinationY = gex::load_native_i16(commandBytes + 0xa);
    gTileDrawWidth = gex::load_native_i16(commandBytes + 0x10);
    gTileDrawHeight = gex::load_native_i16(commandBytes + 0x12);
    gGraphicsTilesTableSlot4 = inner_graphics_tiles_most_inner(commandBytes[4], commandBytes[5], commandBytes[6],
                                                               gex::load_native_u16(commandBytes + 0xe), 0x100);
    if (gTileDrawWidth > 0 && gTileDrawHeight > 0 && gTileDestinationX < gGraphicsViewportWidth) {
        if (gTileDestinationX >= gGraphicsRenderMode) {
            int end = gTileDestinationX + gTileDrawWidth;
            int excess = end - gGraphicsViewportWidth;
            if ((unsigned)end >= (unsigned)gGraphicsViewportWidth)
                gTileDrawWidth -= excess;
        } else {
            int excess = gTileDestinationX + gTileDrawWidth - gGraphicsRenderMode;
            if (excess <= 0)
                return;
            int clip = gTileDrawWidth - excess;
            gTileDestinationX += clip;
            gTileSourceX += clip;
            if (excess > gGraphicsFramebufferWidth)
                excess = gGraphicsFramebufferWidth;
            gTileDrawWidth = excess;
        }
        if (gTileDestinationY >= gGraphicsViewportHeight)
            return;
        if (gTileDestinationY >= gGraphicsTilePixelSize) {
            int end = gTileDestinationY + gTileDrawHeight;
            int excess = end - gGraphicsViewportHeight;
            if ((unsigned)end >= (unsigned)gGraphicsViewportHeight)
                gTileDrawHeight -= excess;
        } else {
            int excess = gTileDestinationY + gTileDrawHeight - gGraphicsTilePixelSize;
            if (excess <= 0)
                return;
            int clip = gTileDrawHeight - excess;
            gTileDestinationY += clip;
            gTileSourceY += clip;
            if (excess > gGraphicsFramebufferHeight)
                excess = gGraphicsFramebufferHeight;
            gTileDrawHeight = excess;
        }
        gGraphicsTilesStateFlagSlot2 = 0x800 - gTileDrawWidth;
        gGraphicsTilesPointer = 0x800 - (gTileDrawWidth << 1);
        unsigned char *src = (unsigned char *)(gTileSourcePalette + (gTileSourceY << 11) + gTileSourceX);
        unsigned short *dst = gFramebufferPtr + gTileDestinationY * 0x400 + gTileDestinationX;
        do {
            int n = gTileDrawWidth - 2;
            while (n >= 0) {
                int c0 = (short)gGraphicsTilesTableSlot4[gex::vram_byte(gTileSourcePalette, src - gTileSourcePalette)];
                int c1 =
                    (short)gGraphicsTilesTableSlot4[gex::vram_byte(gTileSourcePalette, src + 1 - gTileSourcePalette)];
                if (c0) {
                    if (c0 < 0)
                        c0 = ((c0 >> 1) & 0x3def) + ((dst[0] & 0x7bde) >> 1);
                    dst[0] = (unsigned short)c0;
                }
                if (c1) {
                    if (c1 < 0)
                        c1 = ((c1 >> 1) & 0x3def) + ((dst[1] & 0x7bde) >> 1);
                    dst[1] = (unsigned short)c1;
                }
                src += 2;
                dst += 2;
                n -= 2;
            }
            n += 2;
            if (n) {
                int c = (short)gGraphicsTilesTableSlot4[gex::vram_byte(gTileSourcePalette, src - gTileSourcePalette)];
                if (c) {
                    if (c < 0)
                        c = ((c >> 1) & 0x3def) + ((dst[0] & 0x7bde) >> 1);
                    dst[0] = (unsigned short)c;
                }
                ++src;
                ++dst;
            }
            dst += gGraphicsTilesPointer / 2;
            src += gGraphicsTilesStateFlagSlot2;
            --gTileDrawHeight;
        } while (gTileDrawHeight != 0);
    }
}

// --- tiles_blit_direct_16bpp_clipped ---
extern "C" {

void draw_tiles_inner_three(void *commandPacket) {
    unsigned char *commandBytes = (unsigned char *)commandPacket;
    gTileSourceX = commandBytes[12];
    gTileSourceY = commandBytes[13];
    gTileDestinationX = gex::load_native_i16(commandBytes + 8);
    gTileDestinationY = gex::load_native_i16(commandBytes + 10);
    gTileDrawWidth = gex::load_native_i16(commandBytes + 16);
    gTileDrawHeight = gex::load_native_i16(commandBytes + 18);
    gTileDrawColorMode = 0;
    if (commandBytes[4] != 0x80 && commandBytes[5] != 0x80 && commandBytes[6] != 0x80) {
        gTileDrawColorRed = (commandBytes[4] & 0xf8) << 2;
        gTileDrawColorGreen = (commandBytes[5] & 0xf8) << 2;
        gTileDrawColorMode = 1;
        gTileDrawColorBlue = (commandBytes[6] & 0xf8) << 2;
    }
    if (gTileDrawWidth <= 0 || gTileDrawHeight <= 0 || gTileDestinationX >= gGraphicsViewportWidth)
        return;
    if (gTileDestinationX >= gGraphicsRenderMode) {
        int e = gTileDestinationX + gTileDrawWidth - gGraphicsViewportWidth;
        if (e >= 0)
            gTileDrawWidth -= e;
    } else {
        int e = gTileDestinationX + gTileDrawWidth - gGraphicsRenderMode;
        if (e <= 0)
            return;
        int c = gTileDrawWidth - e;
        gTileDestinationX += c;
        gTileSourceX += c;
        gTileDrawWidth = e > gGraphicsFramebufferWidth ? gGraphicsFramebufferWidth : e;
    }
    if (gTileDestinationY >= gGraphicsViewportHeight)
        return;
    if (gTileDestinationY >= gGraphicsTilePixelSize) {
        int e = gTileDestinationY + gTileDrawHeight - gGraphicsViewportHeight;
        if (e >= 0)
            gTileDrawHeight -= e;
    } else {
        int e = gTileDestinationY + gTileDrawHeight - gGraphicsTilePixelSize;
        if (e <= 0)
            return;
        int c = gTileDrawHeight - e;
        gTileDestinationY += c;
        gTileSourceY += c;
        gTileDrawHeight = e > gGraphicsFramebufferHeight ? gGraphicsFramebufferHeight : e;
    }
    gGraphicsTilesPointer = 0x800 - gTileDrawWidth * 2;
    unsigned char *destinationPixels =
        (unsigned char *)gFramebufferPtr + gTileDestinationY * 0x800 + gTileDestinationX * 2;
    unsigned char *sourcePixels = (unsigned char *)gTileSourcePalette + gTileSourceY * 0x800 + gTileSourceX * 2;
    if (!gTileDrawColorMode) {
        do {
            int n = gTileDrawWidth;
            while (n) {
                unsigned short v = *(unsigned short *)sourcePixels;
                sourcePixels += 2;
                if (v)
                    *(unsigned short *)destinationPixels = v;
                destinationPixels += 2;
                --n;
            }
            destinationPixels += gGraphicsTilesPointer;
            sourcePixels += gGraphicsTilesPointer;
            --gTileDrawHeight;
        } while (gTileDrawHeight);
    } else {
        do {
            int n = gTileDrawWidth;
            while (n) {
                unsigned int c = *(unsigned short *)sourcePixels;
                sourcePixels += 2;
                if (c) {
                    unsigned int r = (c & 31) | gTileDrawColorRed, g = ((c >> 5) & 31) | gTileDrawColorGreen,
                                 b = ((c >> 10) & 31) | gTileDrawColorBlue;
                    unsigned int v = gTileColorQuantizationTable[b] << 5;
                    v = (v | gTileColorQuantizationTable[g]) << 5;
                    *(unsigned short *)destinationPixels = (unsigned short)(v | gTileColorQuantizationTable[r]);
                }
                destinationPixels += 2;
                --n;
            }
            destinationPixels += gGraphicsTilesPointer;
            sourcePixels += gGraphicsTilesPointer;
            --gTileDrawHeight;
        } while (gTileDrawHeight);
    }
}
}

// --- tiles_blit_indexed_4bpp_clipped ---
// Four-bit sprite rasterizer.
// Texture bytes hold two palette indexes; index zero is transparent.
extern "C" {

unsigned short *inner_graphics_tiles_most_inner(unsigned char, unsigned char, unsigned char, int, int);

void draw_tiles_inner_one(void *command) {
    const unsigned char *commandBytes = static_cast<const unsigned char *>(command);
    gTileSourceX = commandBytes[0x0c];
    gTileSourceY = commandBytes[0x0d];
    gTileDestinationX = gex::load_native_i16(commandBytes + 8);
    gTileDestinationY = gex::load_native_i16(commandBytes + 0x0a);
    gTileDrawWidth = gex::load_native_i16(commandBytes + 0x10);
    gTileDrawHeight = gex::load_native_i16(commandBytes + 0x12);
    gGraphicsTilesTableSlot4 = inner_graphics_tiles_most_inner(commandBytes[4], commandBytes[5], commandBytes[6],
                                                               gex::load_native_u16(commandBytes + 0x0e), 16);

    int x = gTileDestinationX;
    int y = gTileDestinationY;
    int u = gTileSourceX;
    int v = gTileSourceY;
    int width = gTileDrawWidth;
    int height = gTileDrawHeight;
    if (width <= 0 || height <= 0 || x >= gGraphicsViewportWidth || y >= gGraphicsViewportHeight)
        return;

    if (x < gGraphicsRenderMode) {
        int clippedPixels = gGraphicsRenderMode - x;
        if (clippedPixels >= width)
            return;
        x += clippedPixels;
        u += clippedPixels;
        width -= clippedPixels;
        if (width > gGraphicsFramebufferWidth)
            width = gGraphicsFramebufferWidth;
    } else if (x + width > gGraphicsViewportWidth) {
        width = gGraphicsViewportWidth - x;
    }
    if (y < gGraphicsTilePixelSize) {
        int clippedPixels = gGraphicsTilePixelSize - y;
        if (clippedPixels >= height)
            return;
        y += clippedPixels;
        v += clippedPixels;
        height -= clippedPixels;
        if (height > gGraphicsFramebufferHeight)
            height = gGraphicsFramebufferHeight;
    } else if (y + height > gGraphicsViewportHeight) {
        height = gGraphicsViewportHeight - y;
    }

    gTileSourceX = u;
    gTileSourceY = v;
    gTileDestinationX = x;
    gTileDestinationY = y;
    gTileDrawWidth = width;
    gTileDrawHeight = height;
    gGraphicsTilesPointer = 0x800 - width * 2;
    gGraphicsTilesStateFlagSlot2 = 0x800 - width / 2;

    unsigned short *palette = gGraphicsTilesTableSlot4;
    for (int row = 0; row < height; ++row) {
        const unsigned char *texture = gTileSourcePalette + (v + row) * 0x800;
        unsigned short *screen = gFramebufferPtr + (y + row) * 0x400 + x;
        for (int column = 0; column < width; ++column) {
            int textureX = u + column;
            unsigned char packed = gex::vram_byte(texture, textureX >> 1);
            unsigned int index = (textureX & 1) ? packed >> 4 : packed & 15;
            unsigned short colour = palette[index];
            if (colour != 0)
                screen[column] = colour;
        }
    }
    gTileDrawHeight = 0;
}
}

// --- tiles_blit_indexed_8bpp_clipped ---

extern "C" {

unsigned short *inner_graphics_tiles_most_inner(unsigned char, unsigned char, unsigned char, int, int);

void draw_tiles_inner_two(void *command) {
    const auto *p = static_cast<const unsigned char *>(command);
    gTileSourceX = p[0xc];
    gTileSourceY = p[0xd];
    gTileDestinationX = gex::load_native_i16(p + 8);
    gTileDestinationY = gex::load_native_i16(p + 0xa);
    gTileDrawWidth = gex::load_native_i16(p + 0x10);
    gTileDrawHeight = gex::load_native_i16(p + 0x12);
    gGraphicsTilesTableSlot4 = inner_graphics_tiles_most_inner(p[4], p[5], p[6], gex::load_native_u16(p + 0xe), 0x100);

    if (gTileDrawWidth > 0 && gTileDrawHeight > 0 && gTileDestinationX < gGraphicsViewportWidth) {
        if (gTileDestinationX >= gGraphicsRenderMode) {
            int end = gTileDestinationX + gTileDrawWidth;
            if (static_cast<unsigned>(end) >= static_cast<unsigned>(gGraphicsViewportWidth))
                gTileDrawWidth -= end - gGraphicsViewportWidth;
        } else {
            int visible = gTileDestinationX + gTileDrawWidth - gGraphicsRenderMode;
            if (visible <= 0)
                return;
            int clip = gTileDrawWidth - visible;
            gTileDestinationX += clip;
            gTileSourceX += clip;
            if (visible > gGraphicsFramebufferWidth)
                visible = gGraphicsFramebufferWidth;
            gTileDrawWidth = visible;
        }
        if (gTileDestinationY >= gGraphicsViewportHeight)
            return;
        if (gTileDestinationY >= gGraphicsTilePixelSize) {
            int end = gTileDestinationY + gTileDrawHeight;
            if (static_cast<unsigned>(end) >= static_cast<unsigned>(gGraphicsViewportHeight))
                gTileDrawHeight -= end - gGraphicsViewportHeight;
        } else {
            int visible = gTileDestinationY + gTileDrawHeight - gGraphicsTilePixelSize;
            if (visible <= 0)
                return;
            int clip = gTileDrawHeight - visible;
            gTileDestinationY += clip;
            gTileSourceY += clip;
            if (visible > gGraphicsFramebufferHeight)
                visible = gGraphicsFramebufferHeight;
            gTileDrawHeight = visible;
        }
        gGraphicsTilesStateFlagSlot2 = 0x800 - gTileDrawWidth;
        gGraphicsTilesPointer = 0x800 - gTileDrawWidth * 2;
        auto *src = gTileSourcePalette + gTileSourceY * 0x800 + gTileSourceX;
        auto *dest = gFramebufferPtr + gTileDestinationY * 0x400 + gTileDestinationX;
        do {
            int remaining = gTileDrawWidth - 2;
            while (remaining >= 0) {
                // The x86 loads a dword ending at each entry and uses only its high word.
                unsigned short first =
                    gGraphicsTilesTableSlot4[gex::vram_byte(gTileSourcePalette, src++ - gTileSourcePalette)];
                unsigned short second =
                    gGraphicsTilesTableSlot4[gex::vram_byte(gTileSourcePalette, src++ - gTileSourcePalette)];
                dest += 2;
                if (first)
                    dest[-2] = first;
                if (second)
                    dest[-1] = second;
                remaining -= 2;
            }
            if (remaining + 2) {
                unsigned short color =
                    gGraphicsTilesTableSlot4[gex::vram_byte(gTileSourcePalette, src++ - gTileSourcePalette)];
                ++dest;
                if (color)
                    dest[-1] = color;
            }
            dest += gGraphicsTilesPointer / 2;
            src += gGraphicsTilesStateFlagSlot2;
            --gTileDrawHeight;
        } while (gTileDrawHeight != 0);
    }
}
}

// --- tiles_draw_textured_span_16bpp ---
