#include "gex/engine/render_api.h"
#include "gex/types.h"
#include "gex/engine/unaligned.h"

// --- tiles_rasterize_textured_quad_4bpp ---
struct FrameGuard {
    ~FrameGuard() {}
};
union TileStepper {
    u64 whole;
    struct {
        u32 lo, hi;
    } half;
};
extern "C" int abs(int);
// Raster clipping follows the source replacement viewport, including sprite spans.
/* Extern declarations */
extern "C" {
extern const int gQuadCarry4[2];
extern unsigned int gTileQuadAlpha;

extern unsigned short *inner_graphics_tiles_most_inner(unsigned char, unsigned char, unsigned char, int, int);
extern void draw_tile_layer_one_tiles(int, int, unsigned int, unsigned int, int, int, unsigned int, int);
}

static inline unsigned short blend_rgb555_alpha(unsigned short src, unsigned short dst, unsigned int alpha) {
    const unsigned int inv = 255u - alpha;
    const unsigned int r = ((src & 31u) * alpha + (dst & 31u) * inv + 127u) / 255u;
    const unsigned int g = (((src >> 5) & 31u) * alpha + ((dst >> 5) & 31u) * inv + 127u) / 255u;
    const unsigned int b = (((src >> 10) & 31u) * alpha + ((dst >> 10) & 31u) * inv + 127u) / 255u;
    return static_cast<unsigned short>(r | (g << 5) | (b << 10));
}

static __inline unsigned int TileStepNext(unsigned int cursor) {
    TileStepper pixelStep, pixelDelta;
    pixelStep.half.hi = cursor;
    pixelStep.half.lo = (u32)gGraphicsTilesStateValueSlot3;
    pixelDelta.half.hi = (u32)gGraphicsTilesPointerSlot2;
    pixelDelta.half.lo = (u32)gGraphicsTilesStateValue;
    pixelStep.whole += pixelDelta.whole;
    gGraphicsTilesStateValueSlot3 = pixelStep.half.lo;
    return pixelStep.half.hi;
}

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

extern "C" void draw_tile_layer_one_inner(const void *command, int blendMode) {
    const auto *quad = static_cast<const unsigned char *>(command);
    FrameGuard frameGuard;
    unsigned char boolean_1;
    unsigned int vertexIndexOrTextureStep;
    unsigned short *paletteEntries;
    unsigned int nextVertexOrFixedX;
    int clipLeftAdjustment;
    unsigned int nextEdgeOrFixedY;
    int vertexYOrRowCount;
    int clipTopAdjustment;
    unsigned int secondVertexIndex;
    int textureRowStep;
    unsigned char *destinationPixel;
    int boolean_2;
    [[maybe_unused]] unsigned int unusedSetupValueA;
    [[maybe_unused]] unsigned int unusedSetupValueB;
    [[maybe_unused]] unsigned int unusedSetupValueC;
    int quadData[19];
    int edgeXStep;
    int edgeUStep;
    int edgeVStep;
    unsigned int sourceXBase;
    int textureXStep;
    unsigned int edgeU;
    unsigned int edgeV;
    unsigned int otherEdgeU;
    unsigned int otherEdgeV;
    int edgeX;
    int otherEdgeX;
    [[maybe_unused]] int unusedVertexOffsetA;
    [[maybe_unused]] int unusedVertexOffsetB;
    int otherEdgeSpan;
    int edgeSpan;

    (void)__builtin_return_address(0);
    vertexYOrRowCount = 0;
    clipTopAdjustment = 0;
    gTileDrawWidth = abs((int)gex::load_native_i16(quad + 0x20) - (int)gex::load_native_i16(quad + 8));
    gTileDrawHeight = abs((int)gex::load_native_i16(quad + 0x22) - (int)gex::load_native_i16(quad + 10));
    if (((((gTileDrawWidth <= 0) || (gTileDrawHeight <= 0)) ||
          (gex::load_native_i16(quad + 0x18) != gex::load_native_i16(quad + 8))) ||
         ((gex::load_native_i16(quad + 0x10) != gex::load_native_i16(quad + 0x20) ||
           (gex::load_native_i16(quad + 0x12) != gex::load_native_i16(quad + 10))))) ||
        (gex::load_native_i16(quad + 0x1a) != gex::load_native_i16(quad + 0x22))) {
        quadData[0] = (int)gex::load_native_i16(quad + 8);
        quadData[1] = (int)gex::load_native_i16(quad + 10);
        quadData[4] = (int)gex::load_native_i16(quad + 0x10);
        quadData[5] = (int)gex::load_native_i16(quad + 0x12);
        quadData[2] = (unsigned int)quad[0xc];
        quadData[3] = (unsigned int)quad[0xd];
        if (quad[0x14] == 0) {
            quadData[6] = 0x100;
        } else {
            quadData[6] = (unsigned int)quad[0x14];
        }
        quadData[8] = (int)gex::load_native_i16(quad + 0x18);
        quadData[9] = (int)gex::load_native_i16(quad + 0x1a);
        quadData[7] = (unsigned int)quad[0x15];
        quadData[10] = (unsigned int)quad[0x1c];
        if (quad[0x1d] == 0) {
            quadData[0xb] = 0x100;
        } else {
            quadData[0xb] = (unsigned int)quad[0x1d];
        }
        quadData[0xc] = (int)gex::load_native_i16(quad + 0x20);
        quadData[0xd] = (int)gex::load_native_i16(quad + 0x22);
        if (quad[0x24] == 0) {
            quadData[0xe] = 0x100;
        } else {
            quadData[0xe] = (unsigned int)quad[0x24];
        }
        if (quad[0x25] == 0) {
            quadData[0xf] = 0x100;
        } else {
            quadData[0xf] = (unsigned int)quad[0x25];
        }
        vertexYOrRowCount = quadData[1];
        vertexIndexOrTextureStep = 0;
        if (quadData[5] < vertexYOrRowCount) {
            vertexYOrRowCount = quadData[5];
            vertexIndexOrTextureStep = 1;
        }
        if (quadData[9] < vertexYOrRowCount) {
            vertexIndexOrTextureStep = 2;
            vertexYOrRowCount = quadData[9];
        }
        if (gex::load_native_i16(quad + 0x22) < vertexYOrRowCount) {
            vertexIndexOrTextureStep = 3;
        }
        if (vertexIndexOrTextureStep == 0) {
            nextVertexOrFixedX = 1;
        } else {
            nextVertexOrFixedX = 3;
            if (vertexIndexOrTextureStep != 1) {
                nextVertexOrFixedX = -(unsigned int)(vertexIndexOrTextureStep == 3) & 2;
            }
        }
        secondVertexIndex = vertexIndexOrTextureStep;
        if (quadData[nextVertexOrFixedX * 4 + 1] == quadData[vertexIndexOrTextureStep * 4 + 1]) {
            if (vertexIndexOrTextureStep == 0) {
                secondVertexIndex = 1;
            } else if (vertexIndexOrTextureStep == 1) {
                secondVertexIndex = 3;
            } else {
                secondVertexIndex = -(unsigned int)(vertexIndexOrTextureStep == 3) & 2;
            }
        }
        if (vertexIndexOrTextureStep == 0) {
            nextVertexOrFixedX = 2;
        } else {
            nextVertexOrFixedX = 3;
            if (vertexIndexOrTextureStep != 2) {
                nextVertexOrFixedX = (unsigned int)(vertexIndexOrTextureStep == 3);
            }
        }
        if (quadData[nextVertexOrFixedX * 4 + 1] == quadData[vertexIndexOrTextureStep * 4 + 1]) {
            if (vertexIndexOrTextureStep == 0) {
                vertexIndexOrTextureStep = 2;
            } else if (vertexIndexOrTextureStep == 2) {
                vertexIndexOrTextureStep = 3;
            } else {
                vertexIndexOrTextureStep = (unsigned int)(vertexIndexOrTextureStep == 3);
            }
        }
        if (secondVertexIndex == 0) {
            nextVertexOrFixedX = 1;
        } else {
            nextVertexOrFixedX = 3;
            if (secondVertexIndex != 1) {
                nextVertexOrFixedX = -(unsigned int)(secondVertexIndex == 3) & 2;
            }
        }
        unusedVertexOffsetA = secondVertexIndex * 0x10;
        edgeSpan = quadData[secondVertexIndex * 4 + 1];
        if (quadData[nextVertexOrFixedX * 4 + 1] == edgeSpan) {
            return;
        }
        nextVertexOrFixedX = edgeSpan << 0x10;
        edgeX = quadData[secondVertexIndex * 4] << 0x10;
        edgeU = quadData[secondVertexIndex * 4 + 2] << 0x10;
        edgeV = quadData[secondVertexIndex * 4 + 3] << 0x10;
        if (secondVertexIndex == 0) {
            nextEdgeOrFixedY = 1;
        } else {
            nextEdgeOrFixedY = 3;
            if (secondVertexIndex != 1) {
                nextEdgeOrFixedY = -(unsigned int)(secondVertexIndex == 3) & 2;
            }
        }
        edgeSpan = quadData[nextEdgeOrFixedY * 4 + 1] - edgeSpan;
        if (secondVertexIndex == 0) {
            nextEdgeOrFixedY = 1;
        } else {
            nextEdgeOrFixedY = 3;
            if (secondVertexIndex != 1) {
                nextEdgeOrFixedY = -(unsigned int)(secondVertexIndex == 3) & 2;
            }
        }
        quadData[0x10] = ((quadData[nextEdgeOrFixedY * 4] - quadData[secondVertexIndex * 4]) * 0x10000) / edgeSpan;
        if (secondVertexIndex == 0) {
            nextEdgeOrFixedY = 1;
        } else {
            nextEdgeOrFixedY = 3;
            if (secondVertexIndex != 1) {
                nextEdgeOrFixedY = -(unsigned int)(secondVertexIndex == 3) & 2;
            }
        }
        quadData[0x11] =
            ((quadData[nextEdgeOrFixedY * 4 + 2] - quadData[secondVertexIndex * 4 + 2]) * 0x10000) / edgeSpan;
        if (secondVertexIndex == 0) {
            nextEdgeOrFixedY = 1;
        } else {
            nextEdgeOrFixedY = 3;
            if (secondVertexIndex != 1) {
                nextEdgeOrFixedY = -(unsigned int)(secondVertexIndex == 3) & 2;
            }
        }
        quadData[0x12] =
            ((quadData[nextEdgeOrFixedY * 4 + 3] - quadData[secondVertexIndex * 4 + 3]) * 0x10000) / edgeSpan;
        unusedVertexOffsetB = vertexIndexOrTextureStep * 0x10;
        otherEdgeX = quadData[vertexIndexOrTextureStep * 4] << 0x10;
        otherEdgeU = quadData[vertexIndexOrTextureStep * 4 + 2] << 0x10;
        otherEdgeV = quadData[vertexIndexOrTextureStep * 4 + 3] << 0x10;
        if (vertexIndexOrTextureStep == 0) {
            nextEdgeOrFixedY = 2;
        } else {
            nextEdgeOrFixedY = 3;
            if (vertexIndexOrTextureStep != 2) {
                nextEdgeOrFixedY = (unsigned int)(vertexIndexOrTextureStep == 3);
            }
        }
        otherEdgeSpan = quadData[nextEdgeOrFixedY * 4 + 1] - quadData[vertexIndexOrTextureStep * 4 + 1];
        if (vertexIndexOrTextureStep == 0) {
            nextEdgeOrFixedY = 2;
        } else {
            nextEdgeOrFixedY = 3;
            if (vertexIndexOrTextureStep != 2) {
                nextEdgeOrFixedY = (unsigned int)(vertexIndexOrTextureStep == 3);
            }
        }
        edgeXStep =
            ((quadData[nextEdgeOrFixedY * 4] - quadData[vertexIndexOrTextureStep * 4]) * 0x10000) / otherEdgeSpan;
        if (vertexIndexOrTextureStep == 0) {
            nextEdgeOrFixedY = 2;
        } else {
            nextEdgeOrFixedY = 3;
            if (vertexIndexOrTextureStep != 2) {
                nextEdgeOrFixedY = (unsigned int)(vertexIndexOrTextureStep == 3);
            }
        }
        edgeUStep = ((quadData[nextEdgeOrFixedY * 4 + 2] - quadData[vertexIndexOrTextureStep * 4 + 2]) * 0x10000) /
                    otherEdgeSpan;
        if (vertexIndexOrTextureStep == 0) {
            nextEdgeOrFixedY = 2;
        } else {
            nextEdgeOrFixedY = 3;
            if (vertexIndexOrTextureStep != 2) {
                nextEdgeOrFixedY = (unsigned int)(vertexIndexOrTextureStep == 3);
            }
        }
        edgeVStep = ((quadData[nextEdgeOrFixedY * 4 + 3] - quadData[vertexIndexOrTextureStep * 4 + 3]) * 0x10000) /
                    otherEdgeSpan;
        gGraphicsTilesTableSlot4 = inner_graphics_tiles_most_inner(
            quad[4], quad[5], quad[6], (unsigned int)gex::load_native_u16(quad + 0xe), 0x10);
        do {
            if (vertexIndexOrTextureStep == 0) {
                nextEdgeOrFixedY = 2;
            } else {
                nextEdgeOrFixedY = 3;
                if (vertexIndexOrTextureStep != 2) {
                    nextEdgeOrFixedY = (unsigned int)(vertexIndexOrTextureStep == 3);
                }
            }
            if (secondVertexIndex == nextEdgeOrFixedY) {
                return;
            }
            if (edgeSpan == 0) {
                if (secondVertexIndex == 0) {
                    secondVertexIndex = 1;
                } else if (secondVertexIndex == 1) {
                    secondVertexIndex = 3;
                } else {
                    secondVertexIndex = -(unsigned int)(secondVertexIndex == 3) & 2;
                }
                if (secondVertexIndex == 0) {
                    nextVertexOrFixedX = 1;
                } else {
                    nextVertexOrFixedX = 3;
                    if (secondVertexIndex != 1) {
                        nextVertexOrFixedX = -(unsigned int)(secondVertexIndex == 3) & 2;
                    }
                }
                edgeSpan = quadData[secondVertexIndex * 4 + 1];
                if (quadData[nextVertexOrFixedX * 4 + 1] == edgeSpan) {
                    return;
                }
                nextVertexOrFixedX = edgeSpan << 0x10;
                edgeX = quadData[secondVertexIndex * 4] << 0x10;
                edgeU = quadData[secondVertexIndex * 4 + 2] << 0x10;
                edgeV = quadData[secondVertexIndex * 4 + 3] << 0x10;
                if (secondVertexIndex == 0) {
                    nextEdgeOrFixedY = 1;
                } else {
                    nextEdgeOrFixedY = 3;
                    if (secondVertexIndex != 1) {
                        nextEdgeOrFixedY = -(unsigned int)(secondVertexIndex == 3) & 2;
                    }
                }
                edgeSpan = quadData[nextEdgeOrFixedY * 4 + 1] - edgeSpan;
                if (secondVertexIndex == 0) {
                    nextEdgeOrFixedY = 1;
                } else {
                    nextEdgeOrFixedY = 3;
                    if (secondVertexIndex != 1) {
                        nextEdgeOrFixedY = -(unsigned int)(secondVertexIndex == 3) & 2;
                    }
                }
                quadData[0x10] =
                    ((quadData[nextEdgeOrFixedY * 4] - quadData[secondVertexIndex * 4]) * 0x10000) / edgeSpan;
                if (secondVertexIndex == 0) {
                    nextEdgeOrFixedY = 1;
                } else {
                    nextEdgeOrFixedY = 3;
                    if (secondVertexIndex != 1) {
                        nextEdgeOrFixedY = -(unsigned int)(secondVertexIndex == 3) & 2;
                    }
                }
                quadData[0x11] =
                    ((quadData[nextEdgeOrFixedY * 4 + 2] - quadData[secondVertexIndex * 4 + 2]) * 0x10000) / edgeSpan;
                if (secondVertexIndex == 0) {
                    nextEdgeOrFixedY = 1;
                } else {
                    nextEdgeOrFixedY = 3;
                    if (secondVertexIndex != 1) {
                        nextEdgeOrFixedY = -(unsigned int)(secondVertexIndex == 3) & 2;
                    }
                }
                quadData[0x12] =
                    ((quadData[nextEdgeOrFixedY * 4 + 3] - quadData[secondVertexIndex * 4 + 3]) * 0x10000) / edgeSpan;
            } else {
                do {
                    if (otherEdgeSpan == 0)
                        break;
                    if ((gGraphicsTilePixelSize <= (int)nextVertexOrFixedX >> 0x10) &&
                        ((int)nextVertexOrFixedX >> 0x10 < gGraphicsViewportHeight)) {
                        if (edgeX <= otherEdgeX) {
                            draw_tile_layer_one_tiles(edgeX, otherEdgeX, edgeU, edgeV, otherEdgeU, otherEdgeV,
                                                      nextVertexOrFixedX, blendMode);
                        } else {
                            draw_tile_layer_one_tiles(otherEdgeX, edgeX, otherEdgeU, otherEdgeV, edgeU, edgeV,
                                                      nextVertexOrFixedX, blendMode);
                        }
                    }
                    nextVertexOrFixedX = nextVertexOrFixedX + 0x10000;
                    edgeX = edgeX + quadData[0x10];
                    otherEdgeX = otherEdgeX + edgeXStep;
                    edgeU = edgeU + quadData[0x11];
                    edgeV = edgeV + quadData[0x12];
                    otherEdgeU = otherEdgeU + edgeUStep;
                    otherEdgeSpan = otherEdgeSpan + -1;
                    otherEdgeV = otherEdgeV + edgeVStep;
                    edgeSpan = edgeSpan + -1;
                } while (edgeSpan != 0);
                if (edgeSpan == 0)
                    continue;
            }
            if (otherEdgeSpan == 0) {
                if (vertexIndexOrTextureStep == 0) {
                    vertexIndexOrTextureStep = 2;
                } else if (vertexIndexOrTextureStep == 2) {
                    vertexIndexOrTextureStep = 3;
                } else {
                    vertexIndexOrTextureStep = (unsigned int)(vertexIndexOrTextureStep == 3);
                }
                if (vertexIndexOrTextureStep == 0) {
                    nextEdgeOrFixedY = 2;
                } else {
                    nextEdgeOrFixedY = 3;
                    if (vertexIndexOrTextureStep != 2) {
                        nextEdgeOrFixedY = (unsigned int)(vertexIndexOrTextureStep == 3);
                    }
                }
                if (quadData[nextEdgeOrFixedY * 4 + 1] == quadData[vertexIndexOrTextureStep * 4 + 1]) {
                    return;
                }
                otherEdgeX = quadData[vertexIndexOrTextureStep * 4] << 0x10;
                otherEdgeU = quadData[vertexIndexOrTextureStep * 4 + 2] << 0x10;
                otherEdgeV = quadData[vertexIndexOrTextureStep * 4 + 3] << 0x10;
                if (vertexIndexOrTextureStep == 0) {
                    nextEdgeOrFixedY = 2;
                } else {
                    nextEdgeOrFixedY = 3;
                    if (vertexIndexOrTextureStep != 2) {
                        nextEdgeOrFixedY = (unsigned int)(vertexIndexOrTextureStep == 3);
                    }
                }
                otherEdgeSpan = quadData[nextEdgeOrFixedY * 4 + 1] - quadData[vertexIndexOrTextureStep * 4 + 1];
                if (vertexIndexOrTextureStep == 0) {
                    nextEdgeOrFixedY = 2;
                } else {
                    nextEdgeOrFixedY = 3;
                    if (vertexIndexOrTextureStep != 2) {
                        nextEdgeOrFixedY = (unsigned int)(vertexIndexOrTextureStep == 3);
                    }
                }
                edgeXStep = ((quadData[nextEdgeOrFixedY * 4] - quadData[vertexIndexOrTextureStep * 4]) * 0x10000) /
                            otherEdgeSpan;
                if (vertexIndexOrTextureStep == 0) {
                    nextEdgeOrFixedY = 2;
                } else {
                    nextEdgeOrFixedY = 3;
                    if (vertexIndexOrTextureStep != 2) {
                        nextEdgeOrFixedY = (unsigned int)(vertexIndexOrTextureStep == 3);
                    }
                }
                edgeUStep =
                    ((quadData[nextEdgeOrFixedY * 4 + 2] - quadData[vertexIndexOrTextureStep * 4 + 2]) * 0x10000) /
                    otherEdgeSpan;
                if (vertexIndexOrTextureStep == 0) {
                    nextEdgeOrFixedY = 2;
                } else {
                    nextEdgeOrFixedY = 3;
                    if (vertexIndexOrTextureStep != 2) {
                        nextEdgeOrFixedY = (unsigned int)(vertexIndexOrTextureStep == 3);
                    }
                }
                edgeVStep =
                    ((quadData[nextEdgeOrFixedY * 4 + 3] - quadData[vertexIndexOrTextureStep * 4 + 3]) * 0x10000) /
                    otherEdgeSpan;
            }
            if (vertexIndexOrTextureStep == secondVertexIndex) {
                return;
            }
        } while (1);
    }
    vertexIndexOrTextureStep = 0x100;
    if (quad[0x24] != 0) {
        vertexIndexOrTextureStep = (unsigned int)quad[0x24];
    }
    sourceXBase = (unsigned int)quad[0xc];
    textureXStep = (int)((vertexIndexOrTextureStep - sourceXBase) * 0x10000) / gTileDrawWidth;
    vertexIndexOrTextureStep = 0x100;
    if (quad[0x25] != 0) {
        vertexIndexOrTextureStep = (unsigned int)quad[0x25];
    }
    vertexIndexOrTextureStep = (int)((vertexIndexOrTextureStep - quad[0xd]) * 0x10000) / gTileDrawHeight;
    if (gex::load_native_i16(quad + 0x20) < gex::load_native_i16(quad + 8)) {
        gTileSourceX = sourceXBase + 1;
        gTileDestinationX = (int)gex::load_native_i16(quad + 0x10);
        if (gTileDestinationX >= gGraphicsViewportWidth)
            return;
        if (gTileDestinationX < gGraphicsRenderMode) {
            if (gTileDestinationX + gTileDrawWidth <= gGraphicsRenderMode)
                return;
            gTileDrawWidth += gTileDestinationX - gGraphicsRenderMode;
            gTileDestinationX = gGraphicsRenderMode;
            if (gTileDrawWidth > gGraphicsFramebufferWidth)
                gTileDrawWidth = gGraphicsFramebufferWidth;
        } else if (gTileDestinationX + gTileDrawWidth > gGraphicsViewportWidth) {
            vertexYOrRowCount = gTileDestinationX - gGraphicsViewportWidth + gTileDrawWidth;
            gTileDrawWidth -= vertexYOrRowCount;
        }
        gGraphicsTilesPointerSlot4 = -2;
        gTileDestinationX += gTileDrawWidth - 1;
    } else {
        gTileSourceX = sourceXBase;
        gTileDestinationX = (int)gex::load_native_i16(quad + 8);
        if (gTileDestinationX >= gGraphicsViewportWidth)
            return;
        if (gTileDestinationX < gGraphicsRenderMode) {
            if (gTileDestinationX + gTileDrawWidth <= gGraphicsRenderMode)
                return;
            vertexYOrRowCount = gGraphicsRenderMode - gTileDestinationX;
            gTileDestinationX += vertexYOrRowCount;
            gTileDrawWidth -= vertexYOrRowCount;
            if (gTileDrawWidth > gGraphicsFramebufferWidth)
                gTileDrawWidth = gGraphicsFramebufferWidth;
        } else if (gTileDestinationX + gTileDrawWidth > gGraphicsViewportWidth) {
            gTileDrawWidth = gGraphicsViewportWidth - gTileDestinationX;
        }
        gGraphicsTilesPointerSlot4 = 2;
    }
    if (gex::load_native_i16(quad + 0x22) < gex::load_native_i16(quad + 10)) {
        gTileSourceY = quad[0xd] + 1;
        gTileDestinationY = (int)gex::load_native_i16(quad + 0x22);
        if (gGraphicsViewportHeight <= gTileDestinationY) {
            return;
        }
        if (gTileDestinationY < gGraphicsTilePixelSize) {
            if (gTileDestinationY + gTileDrawHeight <= gGraphicsTilePixelSize) {
                return;
            }
            gTileDrawHeight = gTileDrawHeight + gTileDestinationY - gGraphicsTilePixelSize;
            gTileDestinationY = gGraphicsTilePixelSize;
            if (gGraphicsFramebufferHeight < gTileDrawHeight) {
                gTileDrawHeight = gGraphicsFramebufferHeight;
            }
        } else if (gGraphicsViewportHeight < gTileDestinationY + gTileDrawHeight) {
            clipTopAdjustment = gTileDestinationY - gGraphicsViewportHeight + gTileDrawHeight;
            gTileDrawHeight = gTileDrawHeight - clipTopAdjustment;
        }
        gTileDestinationY = gTileDestinationY + gTileDrawHeight + -1;
        textureRowStep = -0x800;
    } else {
        gTileSourceY = (unsigned int)quad[0xd];
        gTileDestinationY = (int)gex::load_native_i16(quad + 10);
        if (gGraphicsViewportHeight <= gTileDestinationY) {
            return;
        }
        if (gTileDestinationY < gGraphicsTilePixelSize) {
            if (gTileDrawHeight + gTileDestinationY <= gGraphicsTilePixelSize) {
                return;
            }
            clipTopAdjustment = gGraphicsTilePixelSize - gTileDestinationY;
            gTileDrawHeight = gTileDrawHeight - clipTopAdjustment;
            gTileDestinationY = gTileDestinationY + clipTopAdjustment;
            textureRowStep = gGraphicsFramebufferHeight;
            if (gGraphicsFramebufferHeight < gTileDrawHeight)
                gTileDrawHeight = textureRowStep;
        } else if (gGraphicsViewportHeight < gTileDestinationY + gTileDrawHeight) {
            textureRowStep = gGraphicsViewportHeight - gTileDestinationY;
            gTileDrawHeight = textureRowStep;
        }
        textureRowStep = 0x800;
    }
    gGraphicsTilesPointer = textureRowStep - gGraphicsTilesPointerSlot4 * gTileDrawWidth;
    gGraphicsTilesStateValue = textureXStep << 0x10;
    gGraphicsTilesPointerSlot2 = textureXStep >> 0x10;
    gGraphicsTilesStateValueSlot2 = vertexIndexOrTextureStep << 0x10;
    gGraphicsTilesTableSlot6 = (int)(vertexIndexOrTextureStep & 0xffff000f) >> 4;
    nextVertexOrFixedX =
        (unsigned int)vertexYOrRowCount * (unsigned int)textureXStep + ((unsigned int)gTileSourceX << 16);
    *(volatile unsigned int *)&gGraphicsTilesPointerSlot3 = nextVertexOrFixedX;
    *(volatile unsigned int *)&gGraphicsTilesTableSlot7 = nextVertexOrFixedX;
    *(volatile unsigned int *)&gGraphicsTilesPointerSlot3 = nextVertexOrFixedX << 16;
    gGraphicsTilesStateValueSlot3 = nextVertexOrFixedX << 16;
    *(volatile int *)&gGraphicsTilesTableSlot7 = (int)nextVertexOrFixedX >> 16;
    nextEdgeOrFixedY = (unsigned int)clipTopAdjustment * vertexIndexOrTextureStep + ((unsigned int)gTileSourceY << 16);
    *(volatile unsigned int *)&gGraphicsTilesPointerSlot5 = nextEdgeOrFixedY;
    gGraphicsTilesTableSlot7 = ((int)nextVertexOrFixedX >> 16) + ((int)(nextEdgeOrFixedY & 0xffff000f) >> 4);
    *(volatile unsigned int *)&gGraphicsTilesPointerSlot5 = nextEdgeOrFixedY << 16;
    gTilePixelBufferPointer = (gFramebufferPtr + gTileDestinationY * 0x400 + gTileDestinationX);
    paletteEntries = inner_graphics_tiles_most_inner(quad[4], quad[5], quad[6],
                                                     (unsigned int)gex::load_native_u16(quad + 0xe), 0x10);
    vertexYOrRowCount = gTileDrawWidth;
    vertexIndexOrTextureStep = gGraphicsTilesTableSlot7;
    destinationPixel = reinterpret_cast<unsigned char *>(gTilePixelBufferPointer);
    gGraphicsTilesTableSlot4 = paletteEntries;
    if (gTileQuadAlpha < 255) {
        const unsigned int alpha = gTileQuadAlpha;
        do {
            do {
                clipTopAdjustment = gGraphicsTilesPointerSlot4;
                boolean_1 = gTileSourcePalette[vertexIndexOrTextureStep >> 1];
                if ((vertexIndexOrTextureStep & 1) != 0) {
                    boolean_1 = boolean_1 >> 4;
                }
                textureRowStep = TileStepNext(vertexIndexOrTextureStep);
                vertexIndexOrTextureStep = paletteEntries[boolean_1 & 0xf];
                if (vertexIndexOrTextureStep != 0) {
                    gex::store_native_u16(
                        destinationPixel,
                        blend_rgb555_alpha(static_cast<unsigned short>(vertexIndexOrTextureStep),
                                           gex::load_native_u16(destinationPixel), alpha));
                }
                destinationPixel = destinationPixel + clipTopAdjustment;
                vertexYOrRowCount = vertexYOrRowCount + -1;
                vertexIndexOrTextureStep = textureRowStep;
            } while (vertexYOrRowCount != 0);
            boolean_2 = ((unsigned int)(gGraphicsTilesPointerSlot5) + (unsigned int)(gGraphicsTilesStateValueSlot2) <
                         (unsigned int)(gGraphicsTilesPointerSlot5));
            gGraphicsTilesPointerSlot5 = gGraphicsTilesPointerSlot5 + gGraphicsTilesStateValueSlot2;
            gGraphicsTilesStateValueSlot3 = gGraphicsTilesPointerSlot3;
            gGraphicsTilesTableSlot7 = gGraphicsTilesTableSlot7 + gGraphicsTilesTableSlot6 + gQuadCarry4[!boolean_2];
            gTileDrawHeight = gTileDrawHeight + -1;
            vertexYOrRowCount = gTileDrawWidth;
            vertexIndexOrTextureStep = gGraphicsTilesTableSlot7;
            destinationPixel = destinationPixel + gGraphicsTilesPointer;
        } while (gTileDrawHeight != 0);
        return;
    }
    if (blendMode != 0) {
        do {
            do {
                clipTopAdjustment = gGraphicsTilesPointerSlot4;
                boolean_1 = gTileSourcePalette[vertexIndexOrTextureStep >> 1];
                if ((vertexIndexOrTextureStep & 1) != 0) {
                    boolean_1 = boolean_1 >> 4;
                }
                textureRowStep = TileStepNext(vertexIndexOrTextureStep);
                vertexIndexOrTextureStep = paletteEntries[boolean_1 & 0xf];
                if (vertexIndexOrTextureStep != 0) {
                    if (vertexIndexOrTextureStep & 0x8000) {
                        vertexIndexOrTextureStep = (vertexIndexOrTextureStep >> 1 & 0x3def) +
                                                   ((gex::load_native_u16(destinationPixel) & 0x7bde) >> 1);
                    }
                    gex::store_native_u16(destinationPixel, static_cast<unsigned short>(vertexIndexOrTextureStep));
                }
                destinationPixel = destinationPixel + clipTopAdjustment;
                vertexYOrRowCount = vertexYOrRowCount + -1;
                vertexIndexOrTextureStep = textureRowStep;
            } while (vertexYOrRowCount != 0);
            boolean_2 = ((unsigned int)(gGraphicsTilesPointerSlot5) + (unsigned int)(gGraphicsTilesStateValueSlot2) <
                         (unsigned int)(gGraphicsTilesPointerSlot5));
            gGraphicsTilesPointerSlot5 = gGraphicsTilesPointerSlot5 + gGraphicsTilesStateValueSlot2;
            gGraphicsTilesStateValueSlot3 = gGraphicsTilesPointerSlot3;
            gGraphicsTilesTableSlot7 = gGraphicsTilesTableSlot7 + gGraphicsTilesTableSlot6 + gQuadCarry4[!boolean_2];
            gTileDrawHeight = gTileDrawHeight + -1;
            vertexYOrRowCount = gTileDrawWidth;
            vertexIndexOrTextureStep = gGraphicsTilesTableSlot7;
            destinationPixel = destinationPixel + gGraphicsTilesPointer;
        } while (gTileDrawHeight != 0);
        return;
    }
    do {
        do {
            clipTopAdjustment = gGraphicsTilesPointerSlot4;
            boolean_1 = gTileSourcePalette[vertexIndexOrTextureStep >> 1];
            if ((vertexIndexOrTextureStep & 1) != 0) {
                boolean_1 = boolean_1 >> 4;
            }
            clipLeftAdjustment = TileStepNext(vertexIndexOrTextureStep);
            textureRowStep = paletteEntries[boolean_1 & 0xf];
            if (textureRowStep != 0) {
                gex::store_native_u16(destinationPixel, static_cast<unsigned short>(textureRowStep));
            }
            destinationPixel = destinationPixel + clipTopAdjustment;
            vertexYOrRowCount = vertexYOrRowCount + -1;
            vertexIndexOrTextureStep = clipLeftAdjustment;
        } while (vertexYOrRowCount != 0);
        boolean_2 = ((unsigned int)(gGraphicsTilesPointerSlot5) + (unsigned int)(gGraphicsTilesStateValueSlot2) <
                     (unsigned int)(gGraphicsTilesPointerSlot5));
        gGraphicsTilesPointerSlot5 = gGraphicsTilesPointerSlot5 + gGraphicsTilesStateValueSlot2;
        gGraphicsTilesStateValueSlot3 = gGraphicsTilesPointerSlot3;
        gGraphicsTilesTableSlot7 = gGraphicsTilesTableSlot7 + gGraphicsTilesTableSlot6 + gQuadCarry4[!boolean_2];
        gTileDrawHeight = gTileDrawHeight + -1;
        vertexYOrRowCount = gTileDrawWidth;
        vertexIndexOrTextureStep = gGraphicsTilesTableSlot7;
        destinationPixel = destinationPixel + gGraphicsTilesPointer;
    } while (gTileDrawHeight != 0);
    return;
}
