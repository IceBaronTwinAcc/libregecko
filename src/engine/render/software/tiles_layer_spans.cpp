#include "gex/engine/render_api.h"
#include "gex/types.h"
#include "gex/engine/unaligned.h"

extern "C" {

unsigned int gTileQuadAlpha = 255;

static inline unsigned short blend_rgb555_alpha(unsigned short src, unsigned short dst, unsigned int alpha) {
    const unsigned int inv = 255u - alpha;
    const unsigned int r = ((src & 31u) * alpha + (dst & 31u) * inv + 127u) / 255u;
    const unsigned int g = (((src >> 5) & 31u) * alpha + ((dst >> 5) & 31u) * inv + 127u) / 255u;
    const unsigned int b = (((src >> 10) & 31u) * alpha + ((dst >> 10) & 31u) * inv + 127u) / 255u;
    return static_cast<unsigned short>(r | (g << 5) | (b << 10));
}

void draw_tile_layer_three_tiles(int startXFixed, int xEnd, int uStart, unsigned int vStart, int uEnd, int vEnd,
                                 unsigned int destinationY, int blendMode) {
    int count = xEnd;
    int yStart = count >> 16;
    if (yStart <= gGraphicsRenderMode)
        return;
    int xStart = startXFixed >> 16;
    if (xStart >= gGraphicsViewportWidth)
        return;
    count = (count - startXFixed) >> 16;
    if (!count)
        return;
    int x = uStart;
    int y = (int)vStart;
    int xStep = (uEnd - x) / count;
    int yStep = (vEnd - y) / count;
    if (gGraphicsRenderMode > xStart) {
        int clip = gGraphicsRenderMode - xStart;
        x += xStep * clip;
        y += yStep * clip;
        count -= clip;
        gTilePixelBufferPointer = (unsigned short *)(((int)(destinationY & 0xffff001f) >> 5) + gGraphicsRenderMode * 2 +
                                                     (unsigned char *)gFramebufferPtr);
    } else {
        gTilePixelBufferPointer =
            (unsigned short *)(((int)(destinationY & 0xffff001f) >> 5) + xStart * 2 + (unsigned char *)gFramebufferPtr);
    }
    if (yStart > gGraphicsViewportWidth - 1)
        count += (gGraphicsViewportWidth - 1) - yStart;
    if (gTileQuadAlpha < 255) {
        const unsigned int alpha = gTileQuadAlpha;
        count++;
        if (count > 0) {
            do {
                unsigned short color =
                    *(unsigned short *)(((int)(y & 0xffff001f) >> 5) + (x >> 16) * 2 + gTileSourcePalette);
                if (color)
                    *gTilePixelBufferPointer = blend_rgb555_alpha(color, *gTilePixelBufferPointer, alpha);
                gTilePixelBufferPointer++;
                x += xStep;
                y += yStep;
                count--;
            } while (count != 0);
        }
    } else if (blendMode) {
        count++;
        if (count > 0) {
            do {
                unsigned short color =
                    *(unsigned short *)(((int)(y & 0xffff001f) >> 5) + (x >> 16) * 2 + gTileSourcePalette);
                if (color) {
                    if (color < 0x8000)
                        *gTilePixelBufferPointer = color;
                    else
                        *gTilePixelBufferPointer = ((*gTilePixelBufferPointer & 0x7bde) >> 1) + ((color & 0x7bde) >> 1);
                }
                gTilePixelBufferPointer++;
                x += xStep;
                y += yStep;
                count--;
            } while (count != 0);
        }
    } else {
        count++;
        if (count > 0) {
            do {
                unsigned short color =
                    *(unsigned short *)(((int)(y & 0xffff001f) >> 5) + (x >> 16) * 2 + gTileSourcePalette);
                if (color)
                    *gTilePixelBufferPointer = color;
                gTilePixelBufferPointer++;
                x += xStep;
                y += yStep;
                count--;
            } while (count != 0);
        }
    }
}
}

// --- tiles_draw_textured_span_4bpp ---
extern "C" {

void draw_tile_layer_one_tiles(int startXFixed, int xEnd, unsigned int uStart, unsigned int vStart, int uEnd, int vEnd,
                               unsigned int destinationY, int blendMode) {
    int yStart = xEnd >> 16;
    if (gGraphicsRenderMode >= yStart)
        return;
    int xStart = startXFixed >> 16;
    if (gGraphicsViewportWidth <= xStart)
        return;
    int count = (xEnd - startXFixed) >> 16;
    if (count == 0)
        return;
    volatile int uStep = (uEnd - (int)uStart) / count;
    int vStep = (vEnd - (int)vStart) / count;
    if (gGraphicsRenderMode > xStart) {
        int clip = gGraphicsRenderMode - xStart;
        uStart = (unsigned int)((int)uStart + uStep * clip);
        vStart = (unsigned int)((int)vStart + vStep * clip);
        count = count - gGraphicsRenderMode + xStart;
        gTilePixelBufferPointer = (unsigned short *)(((int)(destinationY & 0xffff001f) >> 5) + gGraphicsRenderMode * 2 +
                                                     (unsigned char *)gFramebufferPtr);
    } else {
        gTilePixelBufferPointer =
            (unsigned short *)(((int)(destinationY & 0xffff001f) >> 5) + xStart * 2 + (unsigned char *)gFramebufferPtr);
    }
    if (gGraphicsViewportWidth - 1 < yStart)
        count += (gGraphicsViewportWidth - 1) - yStart;
    if (gTileQuadAlpha < 255) {
        const unsigned int alpha = gTileQuadAlpha;
        ++count;
        while (count > 0) {
            unsigned char tile =
                *(unsigned char *)(((int)(vStart & 0xffff001f) >> 5) + ((int)uStart >> 17) + gTileSourcePalette);
            unsigned int index;
            if (uStart & 0x10000)
                index = (tile & 0xf7) >> 3;
            else
                index = (tile & 0xf) * 2;
            unsigned short color =
                gex::byte_offset_ref<unsigned short>((unsigned char *)gGraphicsTilesTableSlot4 + index);
            if (color != 0)
                *gTilePixelBufferPointer = blend_rgb555_alpha(color, *gTilePixelBufferPointer, alpha);
            ++gTilePixelBufferPointer;
            uStart += uStep;
            vStart += vStep;
            --count;
        }
    } else if (blendMode) {
        ++count;
        while (count > 0) {
            unsigned char tile =
                *(unsigned char *)(((int)(vStart & 0xffff001f) >> 5) + ((int)uStart >> 17) + gTileSourcePalette);
            unsigned int index;
            if (uStart & 0x10000)
                index = (tile & 0xf7) >> 3;
            else
                index = (tile & 0xf) * 2;
            unsigned short color =
                gex::byte_offset_ref<unsigned short>((unsigned char *)gGraphicsTilesTableSlot4 + index);
            if (color != 0) {
                if (color >= 0x8000)
                    color = ((color & 0x7bde) >> 1) + ((*gTilePixelBufferPointer & 0x7bde) >> 1);
                *gTilePixelBufferPointer = color;
            }
            ++gTilePixelBufferPointer;
            uStart += uStep;
            vStart += vStep;
            --count;
        }
    } else {
        ++count;
        while (count > 0) {
            unsigned char tile =
                *(unsigned char *)(((int)(vStart & 0xffff001f) >> 5) + ((int)uStart >> 17) + gTileSourcePalette);
            unsigned int index;
            if (uStart & 0x10000)
                index = (tile & 0xf7) >> 3;
            else
                index = (tile & 0xf) * 2;
            unsigned short color =
                gex::byte_offset_ref<unsigned short>((unsigned char *)gGraphicsTilesTableSlot4 + index);
            if (color != 0) {
                *gTilePixelBufferPointer = color;
            }
            ++gTilePixelBufferPointer;
            uStart += uStep;
            vStart += vStep;
            --count;
        }
    }
}
}

// --- tiles_draw_textured_span_8bpp ---
extern "C" {

void draw_tile_layer_two_tiles(int xRightFixed, int xLeftFixed, int textureXLeftFixed, int textureYLeftFixed,
                               int textureXRightFixed, int textureYRightFixed, unsigned int screenYFixed,
                               int blendEnabled) {
    int xStart = xLeftFixed >> 16;
    int count, stepX, stepY, tx, ty;
    unsigned short color;
    if (gGraphicsRenderMode >= xStart)
        return;
    int xEnd = xRightFixed >> 16;
    if (gGraphicsViewportWidth <= xEnd)
        return;
    count = (xLeftFixed - xRightFixed) >> 16;
    if (count == 0)
        return;
    tx = textureXLeftFixed;
    ty = textureYLeftFixed;
    stepX = (textureXRightFixed - textureXLeftFixed) / count;
    stepY = (textureYRightFixed - textureYLeftFixed) / count;
    if (gGraphicsRenderMode > xEnd) {
        int clip = gGraphicsRenderMode - xEnd;
        tx += clip * stepX;
        ty += clip * stepY;
        count += xEnd;
        int row = (int)(screenYFixed & 0xffff001f) >> 5;
        gTilePixelBufferPointer = (unsigned short *)(row + gGraphicsRenderMode * 2 + (unsigned char *)gFramebufferPtr);
        count -= gGraphicsRenderMode;
    } else {
        int row = (int)(screenYFixed & 0xffff001f) >> 5;
        gTilePixelBufferPointer = (unsigned short *)(row + xEnd * 2 + (unsigned char *)gFramebufferPtr);
    }
    if (gGraphicsViewportWidth - 1 < xStart)
        count += (gGraphicsViewportWidth - 1) - xStart;
    if (gTileQuadAlpha < 255) {
        const unsigned int alpha = gTileQuadAlpha;
        count++;
        if (count > 0)
            do {
                unsigned char tile =
                    *(unsigned char *)(((int)(ty & 0xffff001f) >> 5) + (tx >> 16) + gTileSourcePalette);
                color = *&gGraphicsTilesTableSlot4[tile];
                if (color)
                    *gTilePixelBufferPointer = blend_rgb555_alpha(color, *gTilePixelBufferPointer, alpha);
                gTilePixelBufferPointer++;
                tx += stepX;
                ty += stepY;
                count--;
            } while (count != 0);
    } else if (blendEnabled) {
        count += 1;
        if (count > 0)
            do {
                unsigned char tile =
                    *(unsigned char *)(((int)(ty & 0xffff001f) >> 5) + (tx >> 16) + gTileSourcePalette);
                color = *&gGraphicsTilesTableSlot4[tile];
                if (color) {
                    if (color < 0x8000)
                        *gTilePixelBufferPointer = color;
                    else
                        *gTilePixelBufferPointer = ((*gTilePixelBufferPointer & 0x7bde) >> 1) + ((color & 0x7bde) >> 1);
                }
                gTilePixelBufferPointer++;
                tx += stepX;
                ty += stepY;
                count--;
            } while (count != 0);
    } else {
        count++;
        if (count > 0)
            do {
                unsigned char tile =
                    *(unsigned char *)(((int)(ty & 0xffff001f) >> 5) + (tx >> 16) + gTileSourcePalette);
                color = *&gGraphicsTilesTableSlot4[tile];
                if ((unsigned short)color)
                    *gTilePixelBufferPointer = color;
                gTilePixelBufferPointer++;
                tx += stepX;
                ty += stepY;
                count--;
            } while (count != 0);
    }
}
}

// --- tiles_get_modulated_palette ---
