#include "gex/engine/render_api.h"
#include "gex/types.h"
#include "gex/engine/unaligned.h"
#include "gex/engine/vram_pixels.h"
#include "gex/engine/globals.h"

// --- tiles_rasterize_textured_quad_8bpp ---
// Raster clipping follows the source replacement viewport, including sprite spans.
#define viewport_width gGraphicsViewportWidth

extern "C" {

extern unsigned int gTileQuadAlpha;
unsigned short *inner_graphics_tiles_most_inner(unsigned char, unsigned char, unsigned char, int, int);
void draw_tile_layer_two_tiles(int, int, int, int, int, int, unsigned int, int);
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

extern "C" void draw_tile_layer_two_inner(const void *command, int blendEnabled) {
    const auto *quadData = static_cast<const unsigned char *>(command);
    unsigned int vertexIndex;
    unsigned short *tilePalette;
    unsigned int adjacentVertexOrY;
    int destinationY;
    unsigned int adjacentVertex;
    int destinationX;
    int destinationBottom;
    unsigned char *sourcePixel;
    unsigned int topVertexIndex;
    int destinationCoordinate;
    unsigned char *destinationPixel;
    int boolean_2;
    unsigned int alternateColor;
    int vertexData[19];
    int xStep;
    int uStep;
    int vStep;
    unsigned int sourceX;
    int horizontalScale;
    int secondVertexX;
    unsigned int secondVertexV;
    int firstVertexU;
    unsigned int firstVertexV;
    int firstVertexX;
    int secondVertexU;
    [[maybe_unused]] int unusedVertexOffset;
    [[maybe_unused]] int unusedEdgeOffset;
    int remainingEdgeHeight;
    int remainingScanlines;

    destinationX = 0;
    destinationBottom = 0;
    vertexIndex = (int)gex::load_native_i16(quadData + 0x20) - (int)gex::load_native_i16(quadData + 8);
    adjacentVertexOrY = (int)vertexIndex >> 0x1f;
    gTileDrawWidth = (vertexIndex ^ adjacentVertexOrY) - adjacentVertexOrY;
    vertexIndex = (int)gex::load_native_i16(quadData + 0x22) - (int)gex::load_native_i16(quadData + 10);
    adjacentVertexOrY = (int)vertexIndex >> 0x1f;
    gTileDrawHeight = (vertexIndex ^ adjacentVertexOrY) - adjacentVertexOrY;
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
        destinationX = vertexData[1];
        if (vertexData[5] < vertexData[1]) {
            destinationX = vertexData[5];
        }
        vertexIndex = (unsigned int)(vertexData[5] < vertexData[1]);
        if (vertexData[9] < destinationX) {
            vertexIndex = 2;
            destinationX = vertexData[9];
        }
        if (gex::load_native_i16(quadData + 0x22) < destinationX) {
            vertexIndex = 3;
        }
        if (vertexIndex == 0) {
            adjacentVertexOrY = 1;
        } else {
            adjacentVertexOrY = 3;
            if (vertexIndex != 1) {
                adjacentVertexOrY = -(unsigned int)(vertexIndex == 3) & 2;
            }
        }
        topVertexIndex = vertexIndex;
        if (vertexData[adjacentVertexOrY * 4 + 1] == vertexData[vertexIndex * 4 + 1]) {
            if (vertexIndex == 0) {
                topVertexIndex = 1;
            } else if (vertexIndex == 1) {
                topVertexIndex = 3;
            } else {
                topVertexIndex = -(unsigned int)(vertexIndex == 3) & 2;
            }
        }
        if (vertexIndex == 0) {
            adjacentVertexOrY = 2;
        } else {
            adjacentVertexOrY = 3;
            if (vertexIndex != 2) {
                adjacentVertexOrY = (unsigned int)(vertexIndex == 3);
            }
        }
        if (vertexData[adjacentVertexOrY * 4 + 1] == vertexData[vertexIndex * 4 + 1]) {
            if (vertexIndex == 0) {
                vertexIndex = 2;
            } else if (vertexIndex == 2) {
                vertexIndex = 3;
            } else {
                vertexIndex = (unsigned int)(vertexIndex == 3);
            }
        }
        if (topVertexIndex == 0) {
            adjacentVertexOrY = 1;
        } else {
            adjacentVertexOrY = 3;
            if (topVertexIndex != 1) {
                adjacentVertexOrY = -(unsigned int)(topVertexIndex == 3) & 2;
            }
        }
        unusedVertexOffset = topVertexIndex * 0x10;
        remainingScanlines = vertexData[topVertexIndex * 4 + 1];
        if (vertexData[adjacentVertexOrY * 4 + 1] == remainingScanlines) {
            return;
        }
        adjacentVertexOrY = remainingScanlines << 0x10;
        firstVertexX = vertexData[topVertexIndex * 4] << 0x10;
        secondVertexX = vertexData[topVertexIndex * 4 + 2] << 0x10;
        secondVertexV = vertexData[topVertexIndex * 4 + 3] << 0x10;
        if (topVertexIndex == 0) {
            adjacentVertex = 1;
        } else {
            adjacentVertex = 3;
            if (topVertexIndex != 1) {
                adjacentVertex = -(unsigned int)(topVertexIndex == 3) & 2;
            }
        }
        remainingScanlines = vertexData[adjacentVertex * 4 + 1] - remainingScanlines;
        if (topVertexIndex == 0) {
            adjacentVertex = 1;
        } else {
            adjacentVertex = 3;
            if (topVertexIndex != 1) {
                adjacentVertex = -(unsigned int)(topVertexIndex == 3) & 2;
            }
        }
        vertexData[0x10] =
            ((vertexData[adjacentVertex * 4] - vertexData[topVertexIndex * 4]) * 0x10000) / remainingScanlines;
        if (topVertexIndex == 0) {
            adjacentVertex = 1;
        } else {
            adjacentVertex = 3;
            if (topVertexIndex != 1) {
                adjacentVertex = -(unsigned int)(topVertexIndex == 3) & 2;
            }
        }
        vertexData[0x11] =
            ((vertexData[adjacentVertex * 4 + 2] - vertexData[topVertexIndex * 4 + 2]) * 0x10000) / remainingScanlines;
        if (topVertexIndex == 0) {
            adjacentVertex = 1;
        } else {
            adjacentVertex = 3;
            if (topVertexIndex != 1) {
                adjacentVertex = -(unsigned int)(topVertexIndex == 3) & 2;
            }
        }
        vertexData[0x12] =
            ((vertexData[adjacentVertex * 4 + 3] - vertexData[topVertexIndex * 4 + 3]) * 0x10000) / remainingScanlines;
        unusedEdgeOffset = vertexIndex * 0x10;
        secondVertexU = vertexData[vertexIndex * 4] << 0x10;
        firstVertexU = vertexData[vertexIndex * 4 + 2] << 0x10;
        firstVertexV = vertexData[vertexIndex * 4 + 3] << 0x10;
        if (vertexIndex == 0) {
            adjacentVertex = 2;
        } else {
            adjacentVertex = 3;
            if (vertexIndex != 2) {
                adjacentVertex = (unsigned int)(vertexIndex == 3);
            }
        }
        remainingEdgeHeight = vertexData[adjacentVertex * 4 + 1] - vertexData[vertexIndex * 4 + 1];
        if (vertexIndex == 0) {
            adjacentVertex = 2;
        } else {
            adjacentVertex = 3;
            if (vertexIndex != 2) {
                adjacentVertex = (unsigned int)(vertexIndex == 3);
            }
        }
        xStep = ((vertexData[adjacentVertex * 4] - vertexData[vertexIndex * 4]) * 0x10000) / remainingEdgeHeight;
        if (vertexIndex == 0) {
            adjacentVertex = 2;
        } else {
            adjacentVertex = 3;
            if (vertexIndex != 2) {
                adjacentVertex = (unsigned int)(vertexIndex == 3);
            }
        }
        uStep =
            ((vertexData[adjacentVertex * 4 + 2] - vertexData[vertexIndex * 4 + 2]) * 0x10000) / remainingEdgeHeight;
        if (vertexIndex == 0) {
            adjacentVertex = 2;
        } else {
            adjacentVertex = 3;
            if (vertexIndex != 2) {
                adjacentVertex = (unsigned int)(vertexIndex == 3);
            }
        }
        vStep =
            ((vertexData[adjacentVertex * 4 + 3] - vertexData[vertexIndex * 4 + 3]) * 0x10000) / remainingEdgeHeight;
        gGraphicsTilesTableSlot4 = inner_graphics_tiles_most_inner(
            quadData[4], quadData[5], quadData[6], (unsigned int)gex::load_native_u16(quadData + 0xe), 0x100);
        do {
            if (vertexIndex == 0) {
                adjacentVertex = 2;
            } else {
                adjacentVertex = 3;
                if (vertexIndex != 2) {
                    adjacentVertex = (unsigned int)(vertexIndex == 3);
                }
            }
            if (topVertexIndex == adjacentVertex) {
                return;
            }
            if (remainingScanlines == 0) {
                if (topVertexIndex == 0) {
                    topVertexIndex = 1;
                } else if (topVertexIndex == 1) {
                    topVertexIndex = 3;
                } else {
                    topVertexIndex = -(unsigned int)(topVertexIndex == 3) & 2;
                }
                if (topVertexIndex == 0) {
                    adjacentVertexOrY = 1;
                } else {
                    adjacentVertexOrY = 3;
                    if (topVertexIndex != 1) {
                        adjacentVertexOrY = -(unsigned int)(topVertexIndex == 3) & 2;
                    }
                }
                remainingScanlines = vertexData[topVertexIndex * 4 + 1];
                if (vertexData[adjacentVertexOrY * 4 + 1] == remainingScanlines) {
                    return;
                }
                adjacentVertexOrY = remainingScanlines << 0x10;
                firstVertexX = vertexData[topVertexIndex * 4] << 0x10;
                secondVertexX = vertexData[topVertexIndex * 4 + 2] << 0x10;
                secondVertexV = vertexData[topVertexIndex * 4 + 3] << 0x10;
                if (topVertexIndex == 0) {
                    adjacentVertex = 1;
                } else {
                    adjacentVertex = 3;
                    if (topVertexIndex != 1) {
                        adjacentVertex = -(unsigned int)(topVertexIndex == 3) & 2;
                    }
                }
                remainingScanlines = vertexData[adjacentVertex * 4 + 1] - remainingScanlines;
                if (topVertexIndex == 0) {
                    adjacentVertex = 1;
                } else {
                    adjacentVertex = 3;
                    if (topVertexIndex != 1) {
                        adjacentVertex = -(unsigned int)(topVertexIndex == 3) & 2;
                    }
                }
                vertexData[0x10] =
                    ((vertexData[adjacentVertex * 4] - vertexData[topVertexIndex * 4]) * 0x10000) / remainingScanlines;
                if (topVertexIndex == 0) {
                    adjacentVertex = 1;
                } else {
                    adjacentVertex = 3;
                    if (topVertexIndex != 1) {
                        adjacentVertex = -(unsigned int)(topVertexIndex == 3) & 2;
                    }
                }
                vertexData[0x11] =
                    ((vertexData[adjacentVertex * 4 + 2] - vertexData[topVertexIndex * 4 + 2]) * 0x10000) /
                    remainingScanlines;
                if (topVertexIndex == 0) {
                    adjacentVertex = 1;
                } else {
                    adjacentVertex = 3;
                    if (topVertexIndex != 1) {
                        adjacentVertex = -(unsigned int)(topVertexIndex == 3) & 2;
                    }
                }
                vertexData[0x12] =
                    ((vertexData[adjacentVertex * 4 + 3] - vertexData[topVertexIndex * 4 + 3]) * 0x10000) /
                    remainingScanlines;
            } else {
                do {
                    if (remainingEdgeHeight == 0)
                        break;
                    if ((7 < (int)adjacentVertexOrY >> 0x10) && ((int)adjacentVertexOrY >> 0x10 < 0xe8)) {
                        destinationX = secondVertexU;
                        destinationBottom = firstVertexX;
                        destinationCoordinate = firstVertexU;
                        adjacentVertex = firstVertexV;
                        destinationY = secondVertexX;
                        alternateColor = secondVertexV;
                        if (firstVertexX <= secondVertexU) {
                            destinationX = firstVertexX;
                            destinationBottom = secondVertexU;
                            destinationCoordinate = secondVertexX;
                            adjacentVertex = secondVertexV;
                            destinationY = firstVertexU;
                            alternateColor = firstVertexV;
                        }
                        draw_tile_layer_two_tiles(destinationX, destinationBottom, destinationCoordinate,
                                                  adjacentVertex, destinationY, alternateColor, adjacentVertexOrY,
                                                  blendEnabled);
                    }
                    adjacentVertexOrY = adjacentVertexOrY + 0x10000;
                    firstVertexX = firstVertexX + vertexData[0x10];
                    secondVertexU = secondVertexU + xStep;
                    secondVertexX = secondVertexX + vertexData[0x11];
                    secondVertexV = secondVertexV + vertexData[0x12];
                    firstVertexU = firstVertexU + uStep;
                    remainingEdgeHeight = remainingEdgeHeight + -1;
                    firstVertexV = firstVertexV + vStep;
                    remainingScanlines = remainingScanlines + -1;
                } while (remainingScanlines != 0);
                if (remainingScanlines == 0)
                    continue;
            }
            if (remainingEdgeHeight == 0) {
                if (vertexIndex == 0) {
                    vertexIndex = 2;
                } else if (vertexIndex == 2) {
                    vertexIndex = 3;
                } else {
                    vertexIndex = (unsigned int)(vertexIndex == 3);
                }
                if (vertexIndex == 0) {
                    adjacentVertex = 2;
                } else {
                    adjacentVertex = 3;
                    if (vertexIndex != 2) {
                        adjacentVertex = (unsigned int)(vertexIndex == 3);
                    }
                }
                if (vertexData[adjacentVertex * 4 + 1] == vertexData[vertexIndex * 4 + 1]) {
                    return;
                }
                secondVertexU = vertexData[vertexIndex * 4] << 0x10;
                firstVertexU = vertexData[vertexIndex * 4 + 2] << 0x10;
                firstVertexV = vertexData[vertexIndex * 4 + 3] << 0x10;
                if (vertexIndex == 0) {
                    adjacentVertex = 2;
                } else {
                    adjacentVertex = 3;
                    if (vertexIndex != 2) {
                        adjacentVertex = (unsigned int)(vertexIndex == 3);
                    }
                }
                remainingEdgeHeight = vertexData[adjacentVertex * 4 + 1] - vertexData[vertexIndex * 4 + 1];
                if (vertexIndex == 0) {
                    adjacentVertex = 2;
                } else {
                    adjacentVertex = 3;
                    if (vertexIndex != 2) {
                        adjacentVertex = (unsigned int)(vertexIndex == 3);
                    }
                }
                xStep =
                    ((vertexData[adjacentVertex * 4] - vertexData[vertexIndex * 4]) * 0x10000) / remainingEdgeHeight;
                if (vertexIndex == 0) {
                    adjacentVertex = 2;
                } else {
                    adjacentVertex = 3;
                    if (vertexIndex != 2) {
                        adjacentVertex = (unsigned int)(vertexIndex == 3);
                    }
                }
                uStep = ((vertexData[adjacentVertex * 4 + 2] - vertexData[vertexIndex * 4 + 2]) * 0x10000) /
                        remainingEdgeHeight;
                if (vertexIndex == 0) {
                    adjacentVertex = 2;
                } else {
                    adjacentVertex = 3;
                    if (vertexIndex != 2) {
                        adjacentVertex = (unsigned int)(vertexIndex == 3);
                    }
                }
                vStep = ((vertexData[adjacentVertex * 4 + 3] - vertexData[vertexIndex * 4 + 3]) * 0x10000) /
                        remainingEdgeHeight;
            }
            if (vertexIndex == topVertexIndex) {
                return;
            }
        } while (1);
    }
    vertexIndex = 0x100;
    if (quadData[0x24] != 0) {
        vertexIndex = (unsigned int)quadData[0x24];
    }
    sourceX = (unsigned int)quadData[0xc];
    horizontalScale = (int)((vertexIndex - sourceX) * 0x10000) / gTileDrawWidth;
    vertexIndex = 0x100;
    if (quadData[0x25] != 0) {
        vertexIndex = (unsigned int)quadData[0x25];
    }
    vertexIndex = (int)((vertexIndex - quadData[0xd]) * 0x10000) / gTileDrawHeight;
    if (gex::load_native_i16(quadData + 0x20) < gex::load_native_i16(quadData + 8)) {
        gTileSourceX = sourceX + 1;
        destinationCoordinate = (int)gex::load_native_i16(quadData + 0x20);
        if ((viewport_width - 1) < destinationCoordinate) {
            gTileDestinationX = destinationCoordinate;
            return;
        }
        if (destinationCoordinate < 0) {
            if (destinationCoordinate + gTileDrawWidth < 1) {
                gTileDestinationX = destinationCoordinate;
                return;
            }
            gTileDestinationX = 0;
            gTileDrawWidth = gTileDrawWidth + destinationCoordinate;
            destinationCoordinate = viewport_width;
            if (viewport_width < gTileDrawWidth)
                gTileDrawWidth = destinationCoordinate;
        } else {
            gTileDestinationX = destinationCoordinate;
            if (viewport_width < destinationCoordinate + gTileDrawWidth) {
                destinationX = destinationCoordinate + -viewport_width + gTileDrawWidth;
                destinationCoordinate = gTileDrawWidth - destinationX;
                gTileDrawWidth = destinationCoordinate;
            }
        }
        gGraphicsTilesPointerSlot4 = -2;
        gTileDestinationX = gTileDestinationX + gTileDrawWidth + -1;
    } else {
        destinationCoordinate = (int)gex::load_native_i16(quadData + 8);
        if ((viewport_width - 1) < destinationCoordinate) {
            gTileSourceX = sourceX;
            gTileDestinationX = destinationCoordinate;
            return;
        }
        if (destinationCoordinate < 0) {
            if (destinationCoordinate + gTileDrawWidth < 1) {
                gTileSourceX = sourceX;
                gTileDestinationX = destinationCoordinate;
                return;
            }
            destinationX = -destinationCoordinate;
            gTileDestinationX = 0;
            destinationY = viewport_width;
            gTileDrawWidth = gTileDrawWidth + destinationCoordinate;
            if (viewport_width < gTileDrawWidth)
                gTileDrawWidth = destinationY;
        } else {
            gTileDestinationX = destinationCoordinate;
            if (viewport_width < destinationCoordinate + gTileDrawWidth) {
                destinationY = viewport_width - destinationCoordinate;
                gTileDrawWidth = destinationY;
            }
        }
        gGraphicsTilesPointerSlot4 = 2;
        gTileSourceX = sourceX;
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
            gTileDrawHeight = gTileDrawHeight + gTileDestinationY + -8;
            gTileDestinationY = 8;
            if (0xe0 < gTileDrawHeight) {
                gTileDrawHeight = 0xe0;
            }
        } else if (0xe8 < gTileDestinationY + gTileDrawHeight) {
            destinationBottom = gTileDestinationY + -0xe8 + gTileDrawHeight;
            gTileDrawHeight = gTileDrawHeight - destinationBottom;
        }
        gGraphicsTilesPointer = -0x800;
        gTileDestinationY = gTileDestinationY + gTileDrawHeight + -1;
    } else {
        gTileSourceY = (unsigned int)quadData[0xd];
        gTileDestinationY = (int)gex::load_native_i16(quadData + 10);
        if (0xe7 < gTileDestinationY) {
            return;
        }
        if (gTileDestinationY < 8) {
            if (gTileDrawHeight + gTileDestinationY < 9) {
                return;
            }
            destinationBottom = 8 - gTileDestinationY;
            gTileDrawHeight = gTileDrawHeight - destinationBottom;
            gTileDestinationY = gTileDestinationY + destinationBottom;
            destinationCoordinate = 0xe0;
            if (0xe0 < gTileDrawHeight)
                gTileDrawHeight = destinationCoordinate;
        } else if (0xe8 < gTileDestinationY + gTileDrawHeight) {
            destinationCoordinate = 0xe8 - gTileDestinationY;
            gTileDrawHeight = destinationCoordinate;
        }
        gGraphicsTilesPointer = 0x800;
    }
    gGraphicsTilesPointer = gGraphicsTilesPointer - gGraphicsTilesPointerSlot4 * gTileDrawWidth;
    gGraphicsTilesStateValue = horizontalScale << 0x10;
    gGraphicsTilesPointerSlot2 = horizontalScale >> 0x10;
    gGraphicsTilesStateValueSlot2 = vertexIndex << 0x10;
    gGraphicsTilesTableSlot6 = (int)(vertexIndex & 0xffff001f) >> 5;
    gGraphicsTilesPointerSlot3 = destinationX * horizontalScale * 0x10000;
    gGraphicsTilesTableSlot7 = (((int)(destinationX * horizontalScale + gTileSourceX * 0x10000) >> 0x10) +
                                ((int)((destinationBottom * vertexIndex + gTileSourceY * 0x10000) & 0xffff001f) >> 5));
    gGraphicsTilesPointerSlot5 = destinationBottom * vertexIndex * 0x10000;
    gTilePixelBufferPointer = (gFramebufferPtr + gTileDestinationY * 0x400 + gTileDestinationX);
    gGraphicsTilesStateValueSlot3 = gGraphicsTilesPointerSlot3;
    tilePalette = inner_graphics_tiles_most_inner(quadData[4], quadData[5], quadData[6],
                                                  (unsigned int)gex::load_native_u16(quadData + 0xe), 0x100);
    destinationX = gTileDrawWidth;
    sourcePixel = gTileSourcePalette + gGraphicsTilesTableSlot7;
    destinationPixel = reinterpret_cast<unsigned char *>(gTilePixelBufferPointer);
    gGraphicsTilesTableSlot4 = tilePalette;
    if (gTileQuadAlpha < 255) {
        const unsigned int alpha = gTileQuadAlpha;
        do {
            do {
                destinationCoordinate = gGraphicsTilesPointerSlot4;
                boolean_2 = CARRY4(gGraphicsTilesStateValueSlot3, gGraphicsTilesStateValue);
                gGraphicsTilesStateValueSlot3 = gGraphicsTilesStateValueSlot3 + gGraphicsTilesStateValue;
                destinationBottom = (unsigned int)boolean_2 + gGraphicsTilesPointerSlot2;
                vertexIndex = tilePalette[gex::vram_byte(gTileSourcePalette, sourcePixel - gTileSourcePalette)];
                if (vertexIndex != 0) {
                    gex::store_native_u16(
                        destinationPixel,
                        blend_rgb555_alpha(static_cast<unsigned short>(vertexIndex),
                                           gex::load_native_u16(destinationPixel), alpha));
                }
                destinationPixel = destinationPixel + destinationCoordinate;
                destinationX = destinationX + -1;
                sourcePixel = sourcePixel + destinationBottom;
            } while (destinationX != 0);
            boolean_2 = CARRY4(gGraphicsTilesPointerSlot5, gGraphicsTilesStateValueSlot2);
            gGraphicsTilesPointerSlot5 = gGraphicsTilesPointerSlot5 + gGraphicsTilesStateValueSlot2;
            gGraphicsTilesStateValueSlot3 = gGraphicsTilesPointerSlot3;
            gGraphicsTilesTableSlot7 =
                gGraphicsTilesTableSlot7 + gQuadCarry8And16[!boolean_2] + gGraphicsTilesTableSlot6;
            gTileDrawHeight = gTileDrawHeight + -1;
            destinationX = gTileDrawWidth;
            sourcePixel = gTileSourcePalette + gGraphicsTilesTableSlot7;
            destinationPixel = destinationPixel + gGraphicsTilesPointer;
        } while (gTileDrawHeight != 0);
        return;
    }
    if (blendEnabled != 0) {
        do {
            do {
                destinationCoordinate = gGraphicsTilesPointerSlot4;
                boolean_2 = CARRY4(gGraphicsTilesStateValueSlot3, gGraphicsTilesStateValue);
                gGraphicsTilesStateValueSlot3 = gGraphicsTilesStateValueSlot3 + gGraphicsTilesStateValue;
                destinationBottom = (unsigned int)boolean_2 + gGraphicsTilesPointerSlot2;
                vertexIndex = tilePalette[gex::vram_byte(gTileSourcePalette, sourcePixel - gTileSourcePalette)];
                if (vertexIndex != 0) {
                    if (vertexIndex & 0x8000) {
                        vertexIndex =
                            (vertexIndex >> 1 & 0x3def) + ((gex::load_native_u16(destinationPixel) & 0x7bde) >> 1);
                    }
                    gex::store_native_u16(destinationPixel, (short)vertexIndex);
                }
                destinationPixel = destinationPixel + destinationCoordinate;
                destinationX = destinationX + -1;
                sourcePixel = sourcePixel + destinationBottom;
            } while (destinationX != 0);
            boolean_2 = CARRY4(gGraphicsTilesPointerSlot5, gGraphicsTilesStateValueSlot2);
            gGraphicsTilesPointerSlot5 = gGraphicsTilesPointerSlot5 + gGraphicsTilesStateValueSlot2;
            gGraphicsTilesStateValueSlot3 = gGraphicsTilesPointerSlot3;
            gGraphicsTilesTableSlot7 =
                gGraphicsTilesTableSlot7 + gQuadCarry8And16[!boolean_2] + gGraphicsTilesTableSlot6;
            gTileDrawHeight = gTileDrawHeight + -1;
            destinationX = gTileDrawWidth;
            sourcePixel = gTileSourcePalette + gGraphicsTilesTableSlot7;
            destinationPixel = destinationPixel + gGraphicsTilesPointer;
        } while (gTileDrawHeight != 0);
        return;
    }
    do {
        do {
            destinationY = gGraphicsTilesPointerSlot4;
            boolean_2 = CARRY4(gGraphicsTilesStateValueSlot3, gGraphicsTilesStateValue);
            gGraphicsTilesStateValueSlot3 = gGraphicsTilesStateValueSlot3 + gGraphicsTilesStateValue;
            destinationCoordinate = (unsigned int)boolean_2 + gGraphicsTilesPointerSlot2;
            destinationBottom = tilePalette[gex::vram_byte(gTileSourcePalette, sourcePixel - gTileSourcePalette)];
            if (destinationBottom != 0) {
                gex::store_native_u16(destinationPixel, static_cast<unsigned short>(destinationBottom));
            }
            destinationPixel = destinationPixel + destinationY;
            destinationX = destinationX + -1;
            sourcePixel = sourcePixel + destinationCoordinate;
        } while (destinationX != 0);
        boolean_2 = CARRY4(gGraphicsTilesPointerSlot5, gGraphicsTilesStateValueSlot2);
        gGraphicsTilesPointerSlot5 = gGraphicsTilesPointerSlot5 + gGraphicsTilesStateValueSlot2;
        gGraphicsTilesStateValueSlot3 = gGraphicsTilesPointerSlot3;
        gGraphicsTilesTableSlot7 = gGraphicsTilesTableSlot7 + gQuadCarry8And16[!boolean_2] + gGraphicsTilesTableSlot6;
        gTileDrawHeight = gTileDrawHeight + -1;
        destinationX = gTileDrawWidth;
        sourcePixel = gTileSourcePalette + gGraphicsTilesTableSlot7;
        destinationPixel = destinationPixel + gGraphicsTilesPointer;
    } while (gTileDrawHeight != 0);
    return;
}
