#include "gex/engine/render_api.h"
#include "gex/engine/unaligned.h"
#include "gex/engine/globals.h"
// Raster clipping follows the source replacement viewport, including sprite spans.

extern "C" {

extern unsigned int gTileQuadAlpha;
void draw_tile_layer_three_tiles(int, int, int, unsigned int, int, unsigned int, unsigned int, int);
}

static inline unsigned short blend_rgb555_alpha(unsigned short src, unsigned short dst, unsigned int alpha) {
    const unsigned int inv = 255u - alpha;
    const unsigned int r = ((src & 31u) * alpha + (dst & 31u) * inv + 127u) / 255u;
    const unsigned int g = (((src >> 5) & 31u) * alpha + ((dst >> 5) & 31u) * inv + 127u) / 255u;
    const unsigned int b = (((src >> 10) & 31u) * alpha + ((dst >> 10) & 31u) * inv + 127u) / 255u;
    return static_cast<unsigned short>(r | (g << 5) | (b << 10));
}

static int CARRY4(unsigned int left, unsigned int right) {
    return left + right < left;
}

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

extern "C" void draw_tile_layer_three_inner(const void *command, int blendEnabled) {
    const auto *quadData = static_cast<const unsigned char *>(command);
    unsigned int vertexIndexOrTextureStep;
    int sourcePixelIndexOrHorizontalStep;
    unsigned int nextVertexOrTextureStep;
    int clipAdjustmentOrRowCount;
    unsigned int edgeVertexOrFixedY;
    int clipCoordinateOrVerticalStep;
    int clipAdjustment;
    unsigned int secondVertexOrPixel;
    int textureRowStep;
    unsigned char *destinationPixel;
    int boolean_1;
    unsigned int otherEdgeV;
    int vertexData[19];
    int edgeXStep;
    int edgeUStep;
    int edgeVStep;
    int edgeOrOtherU;
    unsigned int edgeOrOtherV;
    int edgeU;
    unsigned int edgeV;
    int edgeX;
    int otherEdgeX;
    int otherEdgeSpan;
    int edgeSpan;

    clipAdjustmentOrRowCount = 0;
    textureRowStep = 0;
    vertexIndexOrTextureStep = (int)gex::load_native_i16(quadData + 0x20) - (int)gex::load_native_i16(quadData + 8);
    edgeVertexOrFixedY = (int)vertexIndexOrTextureStep >> 0x1f;
    gTileDrawWidth = (vertexIndexOrTextureStep ^ edgeVertexOrFixedY) - edgeVertexOrFixedY;
    vertexIndexOrTextureStep = (int)gex::load_native_i16(quadData + 0x22) - (int)gex::load_native_i16(quadData + 10);
    edgeVertexOrFixedY = (int)vertexIndexOrTextureStep >> 0x1f;
    gTileDrawHeight = (vertexIndexOrTextureStep ^ edgeVertexOrFixedY) - edgeVertexOrFixedY;
    if (((((gTileDrawWidth < 1) || (gTileDrawHeight < 1)) ||
          (gex::load_native_i16(quadData + 0x18) != gex::load_native_i16(quadData + 8))) ||
         ((gex::load_native_i16(quadData + 0x10) != gex::load_native_i16(quadData + 0x20) ||
           (gex::load_native_i16(quadData + 0x12) != gex::load_native_i16(quadData + 10))))) ||
        (gex::load_native_i16(quadData + 0x1a) != gex::load_native_i16(quadData + 0x22))) {
        vertexData[1] = (int)gex::load_native_i16(quadData + 10);
        vertexData[0] = (int)gex::load_native_i16(quadData + 8);
        vertexData[4] = (int)gex::load_native_i16(quadData + 0x10);
        vertexData[5] = (int)gex::load_native_i16(quadData + 0x12);
        vertexData[2] = (unsigned int)quadData[0xc];
        vertexData[3] = (unsigned int)quadData[0xd];
        if (quadData[0x14] == 0) {
            vertexData[6] = 0x100;
        } else {
            vertexData[6] = (unsigned int)quadData[0x14];
        }
        vertexData[9] = (int)gex::load_native_i16(quadData + 0x1a);
        vertexData[8] = (int)gex::load_native_i16(quadData + 0x18);
        vertexData[7] = (unsigned int)quadData[0x15];
        vertexData[10] = (unsigned int)quadData[0x1c];
        if (quadData[0x1d] == 0) {
            vertexData[0xb] = 0x100;
        } else {
            vertexData[0xb] = (unsigned int)quadData[0x1d];
        }
        vertexData[0xc] = (int)gex::load_native_i16(quadData + 0x20);
        vertexData[0xd] = (int)gex::load_native_i16(quadData + 0x22);
        if (quadData[0x24] == 0) {
            vertexData[0xe] = 0x100;
        } else {
            vertexData[0xe] = (unsigned int)quadData[0x24];
        }
        if (quadData[0x25] == 0) {
            vertexData[0xf] = 0x100;
        } else {
            vertexData[0xf] = (unsigned int)quadData[0x25];
        }
        clipAdjustmentOrRowCount = vertexData[1];
        if (vertexData[5] < vertexData[1]) {
            clipAdjustmentOrRowCount = vertexData[5];
        }
        vertexIndexOrTextureStep = (unsigned int)(vertexData[5] < vertexData[1]);
        if (vertexData[9] < clipAdjustmentOrRowCount) {
            vertexIndexOrTextureStep = 2;
            clipAdjustmentOrRowCount = vertexData[9];
        }
        if (gex::load_native_i16(quadData + 0x22) < clipAdjustmentOrRowCount) {
            vertexIndexOrTextureStep = 3;
        }
        if (vertexIndexOrTextureStep == 0) {
            edgeVertexOrFixedY = 1;
        } else {
            edgeVertexOrFixedY = 3;
            if (vertexIndexOrTextureStep != 1) {
                edgeVertexOrFixedY = -(unsigned int)(vertexIndexOrTextureStep == 3) & 2;
            }
        }
        secondVertexOrPixel = vertexIndexOrTextureStep;
        if (vertexData[edgeVertexOrFixedY * 4 + 1] == vertexData[vertexIndexOrTextureStep * 4 + 1]) {
            if (vertexIndexOrTextureStep == 0) {
                secondVertexOrPixel = 1;
            } else if (vertexIndexOrTextureStep == 1) {
                secondVertexOrPixel = 3;
            } else {
                secondVertexOrPixel = -(unsigned int)(vertexIndexOrTextureStep == 3) & 2;
            }
        }
        if (vertexIndexOrTextureStep == 0) {
            edgeVertexOrFixedY = 2;
        } else {
            edgeVertexOrFixedY = 3;
            if (vertexIndexOrTextureStep != 2) {
                edgeVertexOrFixedY = (unsigned int)(vertexIndexOrTextureStep == 3);
            }
        }
        if (vertexData[edgeVertexOrFixedY * 4 + 1] == vertexData[vertexIndexOrTextureStep * 4 + 1]) {
            if (vertexIndexOrTextureStep == 0) {
                vertexIndexOrTextureStep = 2;
            } else if (vertexIndexOrTextureStep == 2) {
                vertexIndexOrTextureStep = 3;
            } else {
                vertexIndexOrTextureStep = (unsigned int)(vertexIndexOrTextureStep == 3);
            }
        }
        if (secondVertexOrPixel == 0) {
            edgeVertexOrFixedY = 1;
        } else {
            edgeVertexOrFixedY = 3;
            if (secondVertexOrPixel != 1) {
                edgeVertexOrFixedY = -(unsigned int)(secondVertexOrPixel == 3) & 2;
            }
        }
        edgeSpan = vertexData[secondVertexOrPixel * 4 + 1];
        if (vertexData[edgeVertexOrFixedY * 4 + 1] == edgeSpan) {
            return;
        }
        edgeVertexOrFixedY = edgeSpan << 0x10;
        edgeX = vertexData[secondVertexOrPixel * 4] << 0x10;
        edgeOrOtherU = vertexData[secondVertexOrPixel * 4 + 2] << 0x10;
        edgeOrOtherV = vertexData[secondVertexOrPixel * 4 + 3] << 0x10;
        if (secondVertexOrPixel == 0) {
            nextVertexOrTextureStep = 1;
        } else {
            nextVertexOrTextureStep = 3;
            if (secondVertexOrPixel != 1) {
                nextVertexOrTextureStep = -(unsigned int)(secondVertexOrPixel == 3) & 2;
            }
        }
        edgeSpan = vertexData[nextVertexOrTextureStep * 4 + 1] - edgeSpan;
        if (secondVertexOrPixel == 0) {
            nextVertexOrTextureStep = 1;
        } else {
            nextVertexOrTextureStep = 3;
            if (secondVertexOrPixel != 1) {
                nextVertexOrTextureStep = -(unsigned int)(secondVertexOrPixel == 3) & 2;
            }
        }
        vertexData[0x10] =
            ((vertexData[nextVertexOrTextureStep * 4] - vertexData[secondVertexOrPixel * 4]) * 0x10000) / edgeSpan;
        if (secondVertexOrPixel == 0) {
            nextVertexOrTextureStep = 1;
        } else {
            nextVertexOrTextureStep = 3;
            if (secondVertexOrPixel != 1) {
                nextVertexOrTextureStep = -(unsigned int)(secondVertexOrPixel == 3) & 2;
            }
        }
        vertexData[0x11] =
            ((vertexData[nextVertexOrTextureStep * 4 + 2] - vertexData[secondVertexOrPixel * 4 + 2]) * 0x10000) /
            edgeSpan;
        if (secondVertexOrPixel == 0) {
            nextVertexOrTextureStep = 1;
        } else {
            nextVertexOrTextureStep = 3;
            if (secondVertexOrPixel != 1) {
                nextVertexOrTextureStep = -(unsigned int)(secondVertexOrPixel == 3) & 2;
            }
        }
        vertexData[0x12] =
            ((vertexData[nextVertexOrTextureStep * 4 + 3] - vertexData[secondVertexOrPixel * 4 + 3]) * 0x10000) /
            edgeSpan;
        otherEdgeX = vertexData[vertexIndexOrTextureStep * 4] << 0x10;
        edgeU = vertexData[vertexIndexOrTextureStep * 4 + 2] << 0x10;
        edgeV = vertexData[vertexIndexOrTextureStep * 4 + 3] << 0x10;
        if (vertexIndexOrTextureStep == 0) {
            nextVertexOrTextureStep = 2;
        } else {
            nextVertexOrTextureStep = 3;
            if (vertexIndexOrTextureStep != 2) {
                nextVertexOrTextureStep = (unsigned int)(vertexIndexOrTextureStep == 3);
            }
        }
        otherEdgeSpan = vertexData[nextVertexOrTextureStep * 4 + 1] - vertexData[vertexIndexOrTextureStep * 4 + 1];
        if (vertexIndexOrTextureStep == 0) {
            nextVertexOrTextureStep = 2;
        } else {
            nextVertexOrTextureStep = 3;
            if (vertexIndexOrTextureStep != 2) {
                nextVertexOrTextureStep = (unsigned int)(vertexIndexOrTextureStep == 3);
            }
        }
        edgeXStep = ((vertexData[nextVertexOrTextureStep * 4] - vertexData[vertexIndexOrTextureStep * 4]) * 0x10000) /
                    otherEdgeSpan;
        if (vertexIndexOrTextureStep == 0) {
            nextVertexOrTextureStep = 2;
        } else {
            nextVertexOrTextureStep = 3;
            if (vertexIndexOrTextureStep != 2) {
                nextVertexOrTextureStep = (unsigned int)(vertexIndexOrTextureStep == 3);
            }
        }
        edgeUStep =
            ((vertexData[nextVertexOrTextureStep * 4 + 2] - vertexData[vertexIndexOrTextureStep * 4 + 2]) * 0x10000) /
            otherEdgeSpan;
        if (vertexIndexOrTextureStep == 0) {
            nextVertexOrTextureStep = 2;
        } else {
            nextVertexOrTextureStep = 3;
            if (vertexIndexOrTextureStep != 2) {
                nextVertexOrTextureStep = (unsigned int)(vertexIndexOrTextureStep == 3);
            }
        }
        edgeVStep =
            ((vertexData[nextVertexOrTextureStep * 4 + 3] - vertexData[vertexIndexOrTextureStep * 4 + 3]) * 0x10000) /
            otherEdgeSpan;
        do {
            if (vertexIndexOrTextureStep == 0) {
                nextVertexOrTextureStep = 2;
            } else {
                nextVertexOrTextureStep = 3;
                if (vertexIndexOrTextureStep != 2) {
                    nextVertexOrTextureStep = (unsigned int)(vertexIndexOrTextureStep == 3);
                }
            }
            if (nextVertexOrTextureStep == secondVertexOrPixel) {
                return;
            }
            if (edgeSpan == 0) {
                if (secondVertexOrPixel == 0) {
                    secondVertexOrPixel = 1;
                } else if (secondVertexOrPixel == 1) {
                    secondVertexOrPixel = 3;
                } else {
                    secondVertexOrPixel = -(unsigned int)(secondVertexOrPixel == 3) & 2;
                }
                if (secondVertexOrPixel == 0) {
                    edgeVertexOrFixedY = 1;
                } else {
                    edgeVertexOrFixedY = 3;
                    if (secondVertexOrPixel != 1) {
                        edgeVertexOrFixedY = -(unsigned int)(secondVertexOrPixel == 3) & 2;
                    }
                }
                edgeSpan = vertexData[secondVertexOrPixel * 4 + 1];
                if (vertexData[edgeVertexOrFixedY * 4 + 1] == edgeSpan) {
                    return;
                }
                edgeVertexOrFixedY = edgeSpan << 0x10;
                edgeX = vertexData[secondVertexOrPixel * 4] << 0x10;
                edgeOrOtherU = vertexData[secondVertexOrPixel * 4 + 2] << 0x10;
                edgeOrOtherV = vertexData[secondVertexOrPixel * 4 + 3] << 0x10;
                if (secondVertexOrPixel == 0) {
                    nextVertexOrTextureStep = 1;
                } else {
                    nextVertexOrTextureStep = 3;
                    if (secondVertexOrPixel != 1) {
                        nextVertexOrTextureStep = -(unsigned int)(secondVertexOrPixel == 3) & 2;
                    }
                }
                edgeSpan = vertexData[nextVertexOrTextureStep * 4 + 1] - edgeSpan;
                if (secondVertexOrPixel == 0) {
                    nextVertexOrTextureStep = 1;
                } else {
                    nextVertexOrTextureStep = 3;
                    if (secondVertexOrPixel != 1) {
                        nextVertexOrTextureStep = -(unsigned int)(secondVertexOrPixel == 3) & 2;
                    }
                }
                vertexData[0x10] =
                    ((vertexData[nextVertexOrTextureStep * 4] - vertexData[secondVertexOrPixel * 4]) * 0x10000) /
                    edgeSpan;
                if (secondVertexOrPixel == 0) {
                    nextVertexOrTextureStep = 1;
                } else {
                    nextVertexOrTextureStep = 3;
                    if (secondVertexOrPixel != 1) {
                        nextVertexOrTextureStep = -(unsigned int)(secondVertexOrPixel == 3) & 2;
                    }
                }
                vertexData[0x11] =
                    ((vertexData[nextVertexOrTextureStep * 4 + 2] - vertexData[secondVertexOrPixel * 4 + 2]) *
                     0x10000) /
                    edgeSpan;
                if (secondVertexOrPixel == 0) {
                    nextVertexOrTextureStep = 1;
                } else {
                    nextVertexOrTextureStep = 3;
                    if (secondVertexOrPixel != 1) {
                        nextVertexOrTextureStep = -(unsigned int)(secondVertexOrPixel == 3) & 2;
                    }
                }
                vertexData[0x12] =
                    ((vertexData[nextVertexOrTextureStep * 4 + 3] - vertexData[secondVertexOrPixel * 4 + 3]) *
                     0x10000) /
                    edgeSpan;
            } else {
                do {
                    if (otherEdgeSpan == 0)
                        break;
                    if ((7 < (int)edgeVertexOrFixedY >> 0x10) && ((int)edgeVertexOrFixedY >> 0x10 < 0xe8)) {
                        clipAdjustmentOrRowCount = otherEdgeX;
                        textureRowStep = edgeX;
                        sourcePixelIndexOrHorizontalStep = edgeU;
                        nextVertexOrTextureStep = edgeV;
                        clipCoordinateOrVerticalStep = edgeOrOtherU;
                        otherEdgeV = edgeOrOtherV;
                        if (edgeX <= otherEdgeX) {
                            clipAdjustmentOrRowCount = edgeX;
                            textureRowStep = otherEdgeX;
                            sourcePixelIndexOrHorizontalStep = edgeOrOtherU;
                            nextVertexOrTextureStep = edgeOrOtherV;
                            clipCoordinateOrVerticalStep = edgeU;
                            otherEdgeV = edgeV;
                        }
                        draw_tile_layer_three_tiles(clipAdjustmentOrRowCount, textureRowStep,
                                                    sourcePixelIndexOrHorizontalStep, nextVertexOrTextureStep,
                                                    clipCoordinateOrVerticalStep, otherEdgeV, edgeVertexOrFixedY,
                                                    blendEnabled);
                    }
                    edgeVertexOrFixedY = edgeVertexOrFixedY + 0x10000;
                    edgeX = edgeX + vertexData[0x10];
                    otherEdgeX = otherEdgeX + edgeXStep;
                    edgeOrOtherU = edgeOrOtherU + vertexData[0x11];
                    edgeOrOtherV = edgeOrOtherV + vertexData[0x12];
                    edgeU = edgeU + edgeUStep;
                    otherEdgeSpan = otherEdgeSpan + -1;
                    edgeV = edgeV + edgeVStep;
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
                    nextVertexOrTextureStep = 2;
                } else {
                    nextVertexOrTextureStep = 3;
                    if (vertexIndexOrTextureStep != 2) {
                        nextVertexOrTextureStep = (unsigned int)(vertexIndexOrTextureStep == 3);
                    }
                }
                if (vertexData[nextVertexOrTextureStep * 4 + 1] == vertexData[vertexIndexOrTextureStep * 4 + 1]) {
                    return;
                }
                otherEdgeX = vertexData[vertexIndexOrTextureStep * 4] << 0x10;
                edgeU = vertexData[vertexIndexOrTextureStep * 4 + 2] << 0x10;
                edgeV = vertexData[vertexIndexOrTextureStep * 4 + 3] << 0x10;
                if (vertexIndexOrTextureStep == 0) {
                    nextVertexOrTextureStep = 2;
                } else {
                    nextVertexOrTextureStep = 3;
                    if (vertexIndexOrTextureStep != 2) {
                        nextVertexOrTextureStep = (unsigned int)(vertexIndexOrTextureStep == 3);
                    }
                }
                otherEdgeSpan =
                    vertexData[nextVertexOrTextureStep * 4 + 1] - vertexData[vertexIndexOrTextureStep * 4 + 1];
                if (vertexIndexOrTextureStep == 0) {
                    nextVertexOrTextureStep = 2;
                } else {
                    nextVertexOrTextureStep = 3;
                    if (vertexIndexOrTextureStep != 2) {
                        nextVertexOrTextureStep = (unsigned int)(vertexIndexOrTextureStep == 3);
                    }
                }
                edgeXStep =
                    ((vertexData[nextVertexOrTextureStep * 4] - vertexData[vertexIndexOrTextureStep * 4]) * 0x10000) /
                    otherEdgeSpan;
                if (vertexIndexOrTextureStep == 0) {
                    nextVertexOrTextureStep = 2;
                } else {
                    nextVertexOrTextureStep = 3;
                    if (vertexIndexOrTextureStep != 2) {
                        nextVertexOrTextureStep = (unsigned int)(vertexIndexOrTextureStep == 3);
                    }
                }
                edgeUStep =
                    ((vertexData[nextVertexOrTextureStep * 4 + 2] - vertexData[vertexIndexOrTextureStep * 4 + 2]) *
                     0x10000) /
                    otherEdgeSpan;
                if (vertexIndexOrTextureStep == 0) {
                    nextVertexOrTextureStep = 2;
                } else {
                    nextVertexOrTextureStep = 3;
                    if (vertexIndexOrTextureStep != 2) {
                        nextVertexOrTextureStep = (unsigned int)(vertexIndexOrTextureStep == 3);
                    }
                }
                edgeVStep =
                    ((vertexData[nextVertexOrTextureStep * 4 + 3] - vertexData[vertexIndexOrTextureStep * 4 + 3]) *
                     0x10000) /
                    otherEdgeSpan;
            }
            if (vertexIndexOrTextureStep == secondVertexOrPixel) {
                return;
            }
        } while (1);
    }
    vertexIndexOrTextureStep = 0x100;
    if (quadData[0x24] != 0) {
        vertexIndexOrTextureStep = (unsigned int)quadData[0x24];
    }
    gTileSourceX = (unsigned int)quadData[0xc];
    sourcePixelIndexOrHorizontalStep = (int)((vertexIndexOrTextureStep - gTileSourceX) * 0x10000) / gTileDrawWidth;
    vertexIndexOrTextureStep = 0x100;
    if (quadData[0x25] != 0) {
        vertexIndexOrTextureStep = (unsigned int)quadData[0x25];
    }
    vertexIndexOrTextureStep = (int)((vertexIndexOrTextureStep - quadData[0xd]) * 0x10000) / gTileDrawHeight;
    if (gex::load_native_i16(quadData + 0x20) < gex::load_native_i16(quadData + 8)) {
        gTileSourceX = gTileSourceX + 1;
        clipCoordinateOrVerticalStep = (int)gex::load_native_i16(quadData + 0x10);
        if ((gGraphicsViewportWidth - 1) < clipCoordinateOrVerticalStep) {
            gTileDestinationX = clipCoordinateOrVerticalStep;
            return;
        }
        if (clipCoordinateOrVerticalStep < 0) {
            if (clipCoordinateOrVerticalStep + gTileDrawWidth < 1) {
                gTileDestinationX = clipCoordinateOrVerticalStep;
                return;
            }
            gTileDestinationX = 0;
            clipAdjustment = gGraphicsViewportWidth;
            gTileDrawWidth = gTileDrawWidth + clipCoordinateOrVerticalStep;
            if (gGraphicsViewportWidth < gTileDrawWidth) {
                gTileDrawWidth = clipAdjustment;
            }
        } else {
            gTileDestinationX = clipCoordinateOrVerticalStep;
            if (gGraphicsViewportWidth < clipCoordinateOrVerticalStep + gTileDrawWidth) {
                clipAdjustmentOrRowCount = clipCoordinateOrVerticalStep + -gGraphicsViewportWidth + gTileDrawWidth;
                clipAdjustment = gTileDrawWidth - clipAdjustmentOrRowCount;
                gTileDrawWidth = clipAdjustment;
            }
        }
        gGraphicsTilesPointerSlot4 = -2;
        gTileDestinationX = gTileDestinationX + gTileDrawWidth + -1;
    } else {
        gTileDestinationX = (int)gex::load_native_i16(quadData + 8);
        if ((gGraphicsViewportWidth - 1) < gTileDestinationX) {
            return;
        }
        if (gTileDestinationX < 0) {
            if (gTileDestinationX + gTileDrawWidth < 1) {
                return;
            }
            clipAdjustmentOrRowCount = -gTileDestinationX;
            gTileDrawWidth = gTileDrawWidth + gTileDestinationX;
            gTileDestinationX = 0;
            clipCoordinateOrVerticalStep = 0;
            if (gGraphicsViewportWidth < gTileDrawWidth) {
                gTileDrawWidth = gGraphicsViewportWidth;
                clipCoordinateOrVerticalStep = gTileDestinationX;
            }
        } else {
            clipCoordinateOrVerticalStep = gTileDestinationX;
            if (gGraphicsViewportWidth < gTileDestinationX + gTileDrawWidth) {
                gTileDrawWidth = gGraphicsViewportWidth - gTileDestinationX;
            }
        }
        gTileDestinationX = clipCoordinateOrVerticalStep;
        gGraphicsTilesPointerSlot4 = 2;
    }
    if (gex::load_native_i16(quadData + 0x22) < gex::load_native_i16(quadData + 10)) {
        gTileSourceY = quadData[0xd] + 1;
        gTileDestinationY = (int)gex::load_native_i16(quadData + 0x22);
        if (0xe7 < gTileDestinationY) {
            return;
        }
        if (gTileDestinationY < 8) {
            if (gTileDestinationY + gTileDrawHeight < 9) {
                return;
            }
            clipCoordinateOrVerticalStep = gTileDestinationY + -8;
            gTileDestinationY = 8;
            gTileDrawHeight = gTileDrawHeight + clipCoordinateOrVerticalStep;
            if (0xe0 < gTileDrawHeight) {
                gTileDrawHeight = 0xe0;
            }
        } else if (0xe8 < gTileDestinationY + gTileDrawHeight) {
            textureRowStep = gTileDestinationY + -0xe8 + gTileDrawHeight;
            gTileDrawHeight = gTileDrawHeight - textureRowStep;
        }
        gTileDestinationY = gTileDestinationY + gTileDrawHeight + -1;
        clipCoordinateOrVerticalStep = -0x800;
    } else {
        gTileSourceY = (unsigned int)quadData[0xd];
        gTileDestinationY = (int)gex::load_native_i16(quadData + 10);
        if (0xe7 < gTileDestinationY) {
            return;
        }
        if (gTileDestinationY < 8) {
            if (gTileDestinationY + gTileDrawHeight < 9) {
                return;
            }
            textureRowStep = 8 - gTileDestinationY;
            gTileDrawHeight = gTileDrawHeight - textureRowStep;
            gTileDestinationY = gTileDestinationY + textureRowStep;
            clipCoordinateOrVerticalStep = 0xe0;
            if (0xe0 < gTileDrawHeight)
                gTileDrawHeight = clipCoordinateOrVerticalStep;
        } else if (0xe8 < gTileDestinationY + gTileDrawHeight) {
            clipCoordinateOrVerticalStep = 0xe8 - gTileDestinationY;
            gTileDrawHeight = clipCoordinateOrVerticalStep;
        }
        clipCoordinateOrVerticalStep = 0x800;
    }
    gGraphicsTilesPointer = clipCoordinateOrVerticalStep - gGraphicsTilesPointerSlot4 * gTileDrawWidth;
    gGraphicsTilesStateValue = sourcePixelIndexOrHorizontalStep << 0x10;
    gGraphicsTilesPointerSlot2 = (sourcePixelIndexOrHorizontalStep >> 0x10) * 2;
    gGraphicsTilesStateValueSlot2 = vertexIndexOrTextureStep << 0x10;
    gGraphicsTilesTableSlot6 = (int)(vertexIndexOrTextureStep & 0xffff001f) >> 5;
    gGraphicsTilesPointerSlot3 = clipAdjustmentOrRowCount * sourcePixelIndexOrHorizontalStep * 0x10000;
    sourcePixelIndexOrHorizontalStep =
        ((int)(clipAdjustmentOrRowCount * sourcePixelIndexOrHorizontalStep + gTileSourceX * 0x10000) >> 0x10) * 2 +
        ((int)((textureRowStep * vertexIndexOrTextureStep + gTileSourceY * 0x10000) & 0xffff001f) >> 5);
    gGraphicsTilesPointerSlot5 = textureRowStep * vertexIndexOrTextureStep * 0x10000;
    destinationPixel =
        reinterpret_cast<unsigned char *>(gFramebufferPtr + gTileDestinationY * 0x400 + gTileDestinationX);
    clipAdjustmentOrRowCount = gTileDrawWidth;
    gGraphicsTilesTableSlot7 = sourcePixelIndexOrHorizontalStep;
    gTilePixelBufferPointer = reinterpret_cast<unsigned short *>(destinationPixel);
    gGraphicsTilesStateValueSlot3 = gGraphicsTilesPointerSlot3;
    if (gTileQuadAlpha < 255) {
        const unsigned int alpha = gTileQuadAlpha;
        do {
            do {
                textureRowStep = gGraphicsTilesPointerSlot4;
                const auto pixel = gex::load_native_u16(gTileSourcePalette + sourcePixelIndexOrHorizontalStep);
                boolean_1 = CARRY4(gGraphicsTilesStateValueSlot3, gGraphicsTilesStateValue);
                gGraphicsTilesStateValueSlot3 = gGraphicsTilesStateValueSlot3 + gGraphicsTilesStateValue;
                sourcePixelIndexOrHorizontalStep =
                    sourcePixelIndexOrHorizontalStep + gGraphicsTilesPointerSlot2 + (unsigned int)boolean_1 * 2;
                if (pixel != 0) {
                    gex::store_native_u16(
                        destinationPixel,
                        blend_rgb555_alpha(pixel, gex::load_native_u16(destinationPixel), alpha));
                }
                destinationPixel = destinationPixel + textureRowStep;
                clipAdjustmentOrRowCount = clipAdjustmentOrRowCount + -1;
            } while (clipAdjustmentOrRowCount != 0);
            boolean_1 = CARRY4(gGraphicsTilesPointerSlot5, gGraphicsTilesStateValueSlot2);
            gGraphicsTilesPointerSlot5 = gGraphicsTilesPointerSlot5 + gGraphicsTilesStateValueSlot2;
            gGraphicsTilesStateValueSlot3 = gGraphicsTilesPointerSlot3;
            sourcePixelIndexOrHorizontalStep =
                gGraphicsTilesTableSlot7 + gGraphicsTilesTableSlot6 + gQuadCarry8And16[!boolean_1];
            destinationPixel = destinationPixel + gGraphicsTilesPointer;
            gGraphicsTilesTableSlot7 = sourcePixelIndexOrHorizontalStep;
            gTileDrawHeight = gTileDrawHeight + -1;
            clipAdjustmentOrRowCount = gTileDrawWidth;
        } while (gTileDrawHeight != 0);
        return;
    }
    if (blendEnabled != 0) {
        do {
            do {
                textureRowStep = gGraphicsTilesPointerSlot4;
                const auto pixel = gex::load_native_u16(gTileSourcePalette + sourcePixelIndexOrHorizontalStep);
                boolean_1 = CARRY4(gGraphicsTilesStateValueSlot3, gGraphicsTilesStateValue);
                gGraphicsTilesStateValueSlot3 = gGraphicsTilesStateValueSlot3 + gGraphicsTilesStateValue;
                sourcePixelIndexOrHorizontalStep =
                    sourcePixelIndexOrHorizontalStep + gGraphicsTilesPointerSlot2 + (unsigned int)boolean_1 * 2;
                vertexIndexOrTextureStep = pixel;
                if (vertexIndexOrTextureStep != 0) {
                    if (vertexIndexOrTextureStep & 0x8000) {
                        vertexIndexOrTextureStep = (vertexIndexOrTextureStep >> 1 & 0x3def) +
                                                   ((gex::load_native_u16(destinationPixel) & 0x7bde) >> 1);
                    }
                    gex::store_native_u16(destinationPixel, (short)vertexIndexOrTextureStep);
                }
                destinationPixel = destinationPixel + textureRowStep;
                clipAdjustmentOrRowCount = clipAdjustmentOrRowCount + -1;
            } while (clipAdjustmentOrRowCount != 0);
            boolean_1 = CARRY4(gGraphicsTilesPointerSlot5, gGraphicsTilesStateValueSlot2);
            gGraphicsTilesPointerSlot5 = gGraphicsTilesPointerSlot5 + gGraphicsTilesStateValueSlot2;
            gGraphicsTilesStateValueSlot3 = gGraphicsTilesPointerSlot3;
            sourcePixelIndexOrHorizontalStep =
                gGraphicsTilesTableSlot7 + gGraphicsTilesTableSlot6 + gQuadCarry8And16[!boolean_1];
            destinationPixel = destinationPixel + gGraphicsTilesPointer;
            gGraphicsTilesTableSlot7 = sourcePixelIndexOrHorizontalStep;
            gTileDrawHeight = gTileDrawHeight + -1;
            clipAdjustmentOrRowCount = gTileDrawWidth;
        } while (gTileDrawHeight != 0);
        return;
    }
    do {
        do {
            textureRowStep = gGraphicsTilesPointerSlot4;
            const auto pixel = gex::load_native_u16(gTileSourcePalette + sourcePixelIndexOrHorizontalStep);
            boolean_1 = CARRY4(gGraphicsTilesStateValueSlot3, gGraphicsTilesStateValue);
            gGraphicsTilesStateValueSlot3 = gGraphicsTilesStateValueSlot3 + gGraphicsTilesStateValue;
            sourcePixelIndexOrHorizontalStep =
                sourcePixelIndexOrHorizontalStep + gGraphicsTilesPointerSlot2 + (unsigned int)boolean_1 * 2;
            if (pixel != 0) {
                gex::store_native_u16(destinationPixel, pixel);
            }
            destinationPixel = destinationPixel + textureRowStep;
            clipAdjustmentOrRowCount = clipAdjustmentOrRowCount + -1;
        } while (clipAdjustmentOrRowCount != 0);
        boolean_1 = CARRY4(gGraphicsTilesPointerSlot5, gGraphicsTilesStateValueSlot2);
        gGraphicsTilesPointerSlot5 = gGraphicsTilesPointerSlot5 + gGraphicsTilesStateValueSlot2;
        gGraphicsTilesStateValueSlot3 = gGraphicsTilesPointerSlot3;
        sourcePixelIndexOrHorizontalStep =
            gGraphicsTilesTableSlot7 + gGraphicsTilesTableSlot6 + gQuadCarry8And16[!boolean_1];
        gGraphicsTilesTableSlot7 = sourcePixelIndexOrHorizontalStep;
        destinationPixel = destinationPixel + gGraphicsTilesPointer;
        gTileDrawHeight = gTileDrawHeight + -1;
        clipAdjustmentOrRowCount = gTileDrawWidth;
    } while (gTileDrawHeight != 0);
    return;
}