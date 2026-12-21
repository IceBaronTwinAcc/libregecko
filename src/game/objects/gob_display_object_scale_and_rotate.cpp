#include "gex/engine/unaligned.h"
#include "gex/engine/palette_source.h"
#include "gex/engine/quarter_sine.h"
#include "gex/engine/tile_packet_links.h"
#include "gex/game/gob.h"
#include "gex/game/object.h"
#include "gex/engine/render_api.h"
#include "gex/engine/render_commands.h"
#include "gex/game/globals.h"
#include "gex/engine/image_cache.h"
#include "gex/engine/direct_draw.h"
#include "gex/engine/glob_runtime.h"

// Archived scale/rotate display translation adapted to a self-contained source.

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

extern "C" int abs(int);

extern "C" GXObFrame *GOB_GetCurrentFrameOrReset(GXObject *);
extern "C" int GEX_WidescreenWidth(void);
extern "C" void graphics_operation_secondary(GXObject *);
extern "C" int math_multiply_signed_fixed_16_16(int, int);
extern "C" void flashing_graphics_inner_two(int *, int *, int);
extern "C" unsigned int graphics_resolve_sprite_modulation_color(unsigned int);
extern "C" DrawCacheEntry *image_clean_one(unsigned char *);
extern "C" DrawCacheEntry *image_operation(unsigned char *);

union PackedPoint {
    struct {
        short x, y;
    } xy;
    unsigned int packed;
};
struct QuadCommand {
    int words[10];
};
struct DirectTexture {
    unsigned short mode;
    unsigned char u, v;
    unsigned int pad;
};

extern "C" void GOB_DisplayObjectScaleAndRotate(GXObject *displayObject) {
    [[maybe_unused]] short *unusedSpriteData;
    unsigned int textureFormat;
    unsigned int rotationAngle;
    int *imageRecord;
    unsigned int packedDisplayOrigin;
    int boolean_1;
    int boolean_2;
    short signed_3;
    short signed_4;
    short signed_5;
    [[maybe_unused]] unsigned short unusedTextureValue;
    int screenOriginX;
    int screenOriginY;
    unsigned int absoluteFixedPointValueB;
    unsigned int cosineMagnitude;
    int sineOrigin;
    unsigned int fixedPointValueC;
    void *tileSelectPtr;
    [[maybe_unused]] unsigned short *unusedTexturePointer8;
    [[maybe_unused]] unsigned short *unusedTexturePointer9;
    [[maybe_unused]] unsigned short *unusedTexturePointer10;
    [[maybe_unused]] unsigned short *unusedTexturePointer11;
    [[maybe_unused]] unsigned short *unusedTexturePointer12;
    [[maybe_unused]] unsigned short *unusedTexturePointer13;
    int imageHeightOrMathTerm;
    short signed_1;
    int fixedPointIntermediate;
    unsigned int fixedPointValueA;
    unsigned int angleSample;
    unsigned int absoluteFixedPointValue;
    int fixedPointProductX;
    int fixedPointProductY;
    int fixedPointTermY;
    [[maybe_unused]] int ***unusedDisplayListPointer;
    short *spriteRegionCursor;
    short signed_2;
    int *tileCommand;
    [[maybe_unused]] unsigned short **unusedTextureTablePointer;
    unsigned int sineValue;
    [[maybe_unused]] int *unusedDisplayDataPointer;
    unsigned int cosineValue;
    int fixedPointProductY2;
    int quarterSineSample;
    [[maybe_unused]] unsigned short **unusedTextureCachePointer;
    short tileSelection;
    short cameraOffsetX;
    short cameraOffsetY;
    PackedPoint point_f0;
    PackedPoint point_ec;
    PackedPoint point_e0;
    PackedPoint point_dc;
    unsigned int colorValue;
    unsigned int transformedCornerY;
    DrawCacheEntry *linkedTextureCursor;
    unsigned short *directTextureCursor;
    [[maybe_unused]] short unusedQuadScratch19;
    [[maybe_unused]] short unusedQuadCoordinateScratch10;
    [[maybe_unused]] short unusedQuadScratch18;
    [[maybe_unused]] short unusedQuadCoordinateScratch9;
    [[maybe_unused]] short unusedQuadScratch17;
    [[maybe_unused]] short unusedQuadCoordinateScratch8;
    [[maybe_unused]] short unusedQuadScratch16;
    [[maybe_unused]] short unusedQuadCoordinateScratch7;
    unsigned int transformedCornerX;
    unsigned int secondTransformedCornerY;
    unsigned int transformedTopLeftX;
    unsigned int transformedBottomRightY;
    unsigned int transformedTopRightX;
    unsigned int transformedBottomRightY2;
    unsigned int transformedBottomRightX;
    [[maybe_unused]] int local_7c_0;
    [[maybe_unused]] int local_7c_1;
    [[maybe_unused]] int local_78_0;
    [[maybe_unused]] int local_78_1;
    [[maybe_unused]] int local_74_0;
    [[maybe_unused]] int local_74_1;
    [[maybe_unused]] int local_70_0;
    [[maybe_unused]] int local_70_1;
    unsigned int absoluteYLowWord;
    unsigned int absoluteXValue;
    unsigned int transformedTopLeftY;
    unsigned int transformedTopRightX2;
    int *imageHeightField;
    PackedPoint point_54;
    PackedPoint point_50;
    PackedPoint point_4c;
    PackedPoint point_48;
    PackedPoint point_44;
    PackedPoint point_40;
    PackedPoint point_3c;
    PackedPoint point_38;
    PackedPoint point_34;
    PackedPoint point_30;
    PackedPoint point_2c;
    PackedPoint point_28;
    unsigned int fixedPointLowWordA;
    unsigned int fixedPointLowWordB;
    unsigned int scaleX;
    unsigned int scaleY;
    unsigned int spriteFlags;
    [[maybe_unused]] unsigned int unusedPositiveXFlag;
    [[maybe_unused]] unsigned int unusedPositiveRotationFlag;
    unsigned int spriteHorizontalFlipMask;
    void *tileOverride;

    rotationAngle = (unsigned int)displayObject->gob_angle;
    scaleX = (unsigned int)displayObject->gob_xScale;
    scaleY = (unsigned int)displayObject->gob_yScale;
    if (rotationAngle == 0) {
        graphics_operation_secondary(displayObject);
        return;
    }
    auto *currentFrame = GOB_GetCurrentFrameOrReset(displayObject);
    if (!currentFrame) {
        return;
    }
    int renderX, renderY;
    gex_resolve_rider_render_position(displayObject, renderX, renderY);
    screenOriginX = renderX - gLevelM1PlayLevelStateFlag + (gRenderCameraOffsetX << 16);
    screenOriginY = renderY - gLevelM1PlayLevelStateFlagSlot3;
    const int viewportRightFixed = (gGraphicsViewportWidth > 0 ? gGraphicsViewportWidth : 320) << 16;
    if (screenOriginX <= (gGraphicsRenderMode << 16) - 0x1000000) {
        return;
    }
    if (screenOriginX >= viewportRightFixed + 0x1000000) {
        return;
    }
    if (screenOriginY <= -0x1000000) {
        return;
    }
    if (screenOriginY >= 0x1f00000) {
        return;
    }
    tileOverride = displayObject->plut();
    if (((displayObject->gob_flags2 & 0x1000000U) == 0) &&
        (displayObject->gob_lastDrawFrame - gGameFrameCounter == -1)) {
        fixedPointIntermediate = displayObject->gob_xpos - displayObject->gob_lastDrawX;
        if (fixedPointIntermediate < 0) {
            fixedPointIntermediate = fixedPointIntermediate + 0x10000;
        }
        cameraOffsetX = (short)(fixedPointIntermediate >> 0x11) - (short)gCameraPreviousFrameXPosition;
        fixedPointIntermediate = displayObject->gob_ypos - displayObject->gob_lastDrawY;
        if (fixedPointIntermediate < 0) {
            fixedPointIntermediate = fixedPointIntermediate + 0x10000;
        }
        cameraOffsetY = (short)(fixedPointIntermediate >> 0x11) - (short)gGraphicsTilesStateFlagSlot3;
        if (abs((int)cameraOffsetY) + abs((int)cameraOffsetX) > 0x64) {
            cameraOffsetX = 0;
            cameraOffsetY = 0;
        }
    } else {
        cameraOffsetX = 0;
        cameraOffsetY = 0;
    }
    const bool direct = gex_renderer_uses_direct_submission();
    auto **extra_cursor = currentFrame->extras;
    if (extra_cursor) {
        const auto *extra = *extra_cursor++;
        while (extra) {
            imageRecord = reinterpret_cast<int *>(extra->image);
            spriteRegionCursor = (short *)(imageRecord + 5);
            if (*spriteRegionCursor != 0) {
                packedDisplayOrigin = extra->offset;
                int originX = packedDisplayOrigin & 0xffff0000;
                int originY = static_cast<int>(packedDisplayOrigin) * 0x10000;
                fixedPointValueA = extra->flags;
                spriteFlags = ((unsigned int)displayObject->gob_flags >> 2) | fixedPointValueA;
                if ((spriteFlags & 0x80000000) != 0) {
                    fixedPointIntermediate = *imageRecord - imageRecord[2];
                } else {
                    fixedPointIntermediate = imageRecord[2];
                }
                if ((spriteFlags & 0x40000000) != 0) {
                    imageHeightOrMathTerm = imageRecord[1] - imageRecord[3];
                } else {
                    imageHeightOrMathTerm = imageRecord[3];
                }
                if ((spriteFlags & 0x20000000) != 0) {
                    fixedPointIntermediate = (screenOriginX - originX) - fixedPointIntermediate;
                } else {
                    fixedPointIntermediate = fixedPointIntermediate + originX + screenOriginX;
                }
                if ((spriteFlags & 0x10000000) != 0) {
                    imageHeightOrMathTerm = (screenOriginY - imageHeightOrMathTerm) + -originY;
                } else {
                    imageHeightOrMathTerm = imageHeightOrMathTerm + originY + screenOriginY;
                }
                spriteFlags = spriteFlags ^ spriteFlags * 4;
                spriteHorizontalFlipMask = spriteFlags & 0x80000000;
                if (spriteHorizontalFlipMask != 0) {
                    fixedPointProductX = fixedPointIntermediate;
                    fixedPointIntermediate = fixedPointIntermediate - *imageRecord;
                } else {
                    fixedPointProductX = fixedPointIntermediate + *imageRecord;
                }
                spriteFlags = spriteFlags & 0x40000000;
                if (spriteFlags != 0) {
                    fixedPointProductY2 = imageHeightOrMathTerm;
                    imageHeightOrMathTerm = imageHeightOrMathTerm - imageRecord[1];
                } else {
                    fixedPointProductY2 = imageHeightOrMathTerm + imageRecord[1];
                }
                imageHeightField = imageRecord + 1;
                transformedTopLeftX = (unsigned int)(fixedPointIntermediate - screenOriginX);
                transformedTopRightX = (unsigned int)(fixedPointProductX - screenOriginX);
                transformedTopLeftY = (unsigned int)(imageHeightOrMathTerm - screenOriginY);
                transformedBottomRightY = (unsigned int)(fixedPointProductY2 - screenOriginY);
                sineValue = [&]() -> unsigned int {
                    fixedPointValueA = rotationAngle & 0xffff0000;
                    if ((int)fixedPointValueA >= 0) {
                        if ((int)fixedPointValueA > 0x1000000) {
                            angleSample = (int)rotationAngle >> 0x10;
                            fixedPointIntermediate = (int)angleSample % 0x100;
                            if (0x80 < fixedPointIntermediate) {
                                if (fixedPointIntermediate + -0x80 > 0x40) {
                                    fixedPointIntermediate = gex::quarter_sine(256, -fixedPointIntermediate);
                                } else {
                                    fixedPointIntermediate = gex::quarter_sine(-128, fixedPointIntermediate);
                                }
                                return -fixedPointIntermediate;
                            }
                            if (fixedPointIntermediate > 0x40) {
                                sineValue = gex::quarter_sine(128, -fixedPointIntermediate);
                            } else {
                                sineValue = gex::quarter_sine(0, fixedPointIntermediate);
                            }
                        } else {
                            if (0x800000 < (int)fixedPointValueA) {
                                angleSample = (int)rotationAngle >> 0x10;
                                if ((int)(angleSample - 0x80) > 0x40) {
                                    sineOrigin = 256;
                                    fixedPointIntermediate = gex::quarter_sine(sineOrigin, -angleSample);
                                } else {
                                    fixedPointIntermediate = gex::quarter_sine(-128, angleSample);
                                }
                                return -fixedPointIntermediate;
                            }
                            if ((int)fixedPointValueA > 0x400000) {
                                angleSample = (int)rotationAngle >> 0x10;
                                sineValue = gex::quarter_sine(128, -angleSample);
                            } else {
                                angleSample = (int)rotationAngle >> 0x10;
                                sineValue = gex::quarter_sine(0, angleSample);
                            }
                        }
                    } else {
                        if ((int)fixedPointValueA < -0x1000000) {
                            angleSample = (int)rotationAngle >> 0x10;
                            fixedPointIntermediate = -(int)angleSample % 0x100;
                            if (fixedPointIntermediate > 0x80) {
                                if (fixedPointIntermediate + -0x80 > 0x40) {
                                    fixedPointIntermediate = -gex::quarter_sine(256, -fixedPointIntermediate);
                                } else {
                                    fixedPointIntermediate = -gex::quarter_sine(-128, fixedPointIntermediate);
                                }
                            } else {
                                if (fixedPointIntermediate > 0x40) {
                                    fixedPointIntermediate = gex::quarter_sine(128, -fixedPointIntermediate);
                                } else {
                                    fixedPointIntermediate = gex::quarter_sine(0, fixedPointIntermediate);
                                }
                            }
                        } else if ((int)fixedPointValueA < -0x800000) {
                            angleSample = (int)rotationAngle >> 0x10;
                            if ((int)(-0x80 - angleSample) > 0x40) {
                                fixedPointIntermediate = -gex::quarter_sine(256, angleSample);
                            } else {
                                fixedPointIntermediate = -gex::quarter_sine(-128, -angleSample);
                            }
                        } else {
                            if ((int)fixedPointValueA < -0x400000) {
                                angleSample = (int)rotationAngle >> 0x10;
                                fixedPointIntermediate = gex::quarter_sine(128, angleSample);
                            } else {
                                angleSample = (int)rotationAngle >> 0x10;
                                sineOrigin = 0;
                                return -gex::quarter_sine(sineOrigin, -angleSample);
                            }
                        }
                        sineValue = -fixedPointIntermediate;
                    }
                    return sineValue;
                }();
                cosineValue = [&]() -> unsigned int {
                    cosineValue = angleSample + 0x40;
                    if ((int)cosineValue >= 0) {
                        if ((int)cosineValue > 0x100) {
                            fixedPointIntermediate = (int)cosineValue % 0x100;
                            if (0x80 < fixedPointIntermediate) {
                                if (fixedPointIntermediate + -0x80 > 0x40) {
                                    quarterSineSample = gex::quarter_sine(256, -fixedPointIntermediate);
                                } else {
                                    quarterSineSample = gex::quarter_sine(-128, fixedPointIntermediate);
                                }
                                return -quarterSineSample;
                            }
                            if (fixedPointIntermediate > 0x40) {
                                cosineValue = gex::quarter_sine(128, -fixedPointIntermediate);
                            } else {
                                cosineValue = gex::quarter_sine(0, fixedPointIntermediate);
                            }
                        } else {
                            if (0x80 < (int)(angleSample + 0x40)) {
                                if ((int)(angleSample - 0x40) > 0x40) {
                                    sineOrigin = 192;
                                    quarterSineSample = gex::quarter_sine(sineOrigin, -angleSample);
                                } else {
                                    quarterSineSample = gex::quarter_sine(-64, angleSample);
                                }
                                return -quarterSineSample;
                            }
                            if ((int)(angleSample + 0x40) > 0x40) {
                                cosineValue = gex::quarter_sine(64, -angleSample);
                            } else {
                                cosineValue = gex::quarter_sine(64, angleSample);
                            }
                        }
                    } else {
                        if ((int)(angleSample + 0x40) < -0x100) {
                            fixedPointIntermediate = (-(int)angleSample - 0x40) % 0x100;
                            if (fixedPointIntermediate > 0x80) {
                                if (fixedPointIntermediate + -0x80 > 0x40) {
                                    quarterSineSample = -gex::quarter_sine(256, -fixedPointIntermediate);
                                } else {
                                    quarterSineSample = -gex::quarter_sine(-128, fixedPointIntermediate);
                                }
                            } else {
                                if (fixedPointIntermediate > 0x40) {
                                    quarterSineSample = gex::quarter_sine(128, -fixedPointIntermediate);
                                } else {
                                    quarterSineSample = gex::quarter_sine(0, fixedPointIntermediate);
                                }
                            }
                        } else if ((int)(angleSample + 0x40) < -0x80) {
                            if ((int)(-0xc0 - angleSample) > 0x40) {
                                quarterSineSample = -gex::quarter_sine(320, angleSample);
                            } else {
                                quarterSineSample = -gex::quarter_sine(-192, -angleSample);
                            }
                        } else {
                            if ((int)(angleSample + 0x40) < -0x40) {
                                quarterSineSample = gex::quarter_sine(192, angleSample);
                            } else {
                                sineOrigin = -64;
                                return -gex::quarter_sine(sineOrigin, -angleSample);
                            }
                        }
                        cosineValue = -quarterSineSample;
                    }
                    return cosineValue;
                }();
                absoluteXValue = (unsigned int)abs((int)transformedTopLeftX);
                absoluteFixedPointValue = (unsigned int)abs((int)cosineValue);
                fixedPointLowWordA = absoluteFixedPointValue & 0xffff;
                fixedPointIntermediate = fixedPointLowWordA + (absoluteFixedPointValue & 0xffff0000);
                imageHeightOrMathTerm = (int)absoluteXValue >> 0x10;
                absoluteXValue = absoluteXValue & 0xffff;
                fixedPointProductX = ((int)(fixedPointLowWordA * absoluteXValue) >> 0x10) +
                                     fixedPointIntermediate * imageHeightOrMathTerm +
                                     ((int)absoluteFixedPointValue >> 0x10) * absoluteXValue;
                unusedPositiveXFlag = (unsigned int)(0 < (int)transformedTopLeftX);
                if ((0 < (int)cosineValue) != (0 < (int)transformedTopLeftX)) {
                    fixedPointProductX = -fixedPointProductX;
                }
                absoluteFixedPointValueB = (unsigned int)abs((int)transformedTopLeftY);
                cosineMagnitude = (unsigned int)abs((int)sineValue);
                fixedPointLowWordB = cosineMagnitude & 0xffff;
                fixedPointProductY = fixedPointLowWordB + (cosineMagnitude & 0xffff0000);
                absoluteYLowWord = absoluteFixedPointValueB & 0xffff;
                fixedPointTermY = (int)absoluteFixedPointValueB >> 0x10;
                fixedPointProductY2 = ((int)cosineMagnitude >> 0x10) * absoluteYLowWord +
                                      ((int)(fixedPointLowWordB * absoluteYLowWord) >> 0x10) +
                                      fixedPointProductY * fixedPointTermY;
                unusedPositiveRotationFlag = (unsigned int)(0 < (int)sineValue);
                if ((0 < (int)transformedTopLeftY) == (0 < (int)sineValue)) {
                    fixedPointProductY2 = -fixedPointProductY2;
                }
                transformedCornerX = (unsigned int)(fixedPointProductX + fixedPointProductY2);
                fixedPointIntermediate = ((int)(fixedPointLowWordA * absoluteYLowWord) >> 0x10) +
                                         fixedPointIntermediate * fixedPointTermY +
                                         ((int)absoluteFixedPointValue >> 0x10) * absoluteYLowWord;
                if ((unsigned int)(0 < (int)cosineValue) != (unsigned int)(0 < (int)transformedTopLeftY)) {
                    fixedPointIntermediate = -fixedPointIntermediate;
                }
                imageHeightOrMathTerm = ((int)cosineMagnitude >> 0x10) * absoluteXValue +
                                        ((int)(fixedPointLowWordB * absoluteXValue) >> 0x10) +
                                        fixedPointProductY * imageHeightOrMathTerm;
                if ((0 < (int)sineValue) != (0 < (int)transformedTopLeftX)) {
                    imageHeightOrMathTerm = -imageHeightOrMathTerm;
                }
                transformedCornerY = (unsigned int)(fixedPointIntermediate + imageHeightOrMathTerm);
                secondTransformedCornerY = transformedCornerY;
                fixedPointValueA = sineValue;
                angleSample = cosineValue;
                fixedPointValueC = (unsigned int)abs((int)transformedTopRightX);
                sineValue = (unsigned int)abs((int)angleSample);
                cosineValue = fixedPointValueC & 0xffff;
                fixedPointIntermediate =
                    ((int)((sineValue & 0xffff) * cosineValue) >> 0x10) +
                    ((sineValue & 0xffff0000) + (sineValue & 0xffff)) * ((int)fixedPointValueC >> 0x10) +
                    ((int)sineValue >> 0x10) * cosineValue;
                if ((0 < (int)angleSample) != (0 < (int)transformedTopRightX)) {
                    fixedPointIntermediate = -fixedPointIntermediate;
                }
                transformedBottomRightY2 = transformedBottomRightY;
                transformedBottomRightX = transformedCornerX;
                transformedTopRightX2 = transformedTopRightX;
                imageHeightOrMathTerm =
                    math_multiply_signed_fixed_16_16((int)transformedTopLeftY, (int)fixedPointValueA);
                fixedPointValueC = (unsigned int)(fixedPointIntermediate - imageHeightOrMathTerm);
                fixedPointIntermediate = math_multiply_signed_fixed_16_16((int)transformedTopLeftY, (int)angleSample);
                imageHeightOrMathTerm =
                    math_multiply_signed_fixed_16_16((int)transformedTopRightX2, (int)fixedPointValueA);
                angleSample = (unsigned int)(imageHeightOrMathTerm + fixedPointIntermediate);
                flashing_graphics_inner_two((int *)&transformedTopLeftX, (int *)&transformedBottomRightY,
                                            (int)rotationAngle);
                flashing_graphics_inner_two((int *)&transformedTopRightX, (int *)&transformedBottomRightY2,
                                            (int)rotationAngle);
                fixedPointValueA = fixedPointValueC;
                if (scaleX != 0x10000) {
                    fixedPointValueA = (unsigned int)abs((int)transformedBottomRightX);
                    sineValue = (unsigned int)abs((int)scaleX);
                    fixedPointIntermediate = (int)sineValue >> 0x10;
                    cosineValue = sineValue & 0xffff;
                    transformedCornerX =
                        ((int)(cosineValue * (fixedPointValueA & 0xffff)) >> 0x10) +
                        ((fixedPointValueA & 0xffff0000) + (fixedPointValueA & 0xffff)) * fixedPointIntermediate +
                        ((int)fixedPointValueA >> 0x10) * cosineValue;
                    boolean_1 = (0 < (int)scaleX) ? 1 : 0;
                    if ((0 < (int)transformedBottomRightX) != boolean_1) {
                        transformedCornerX = -transformedCornerX;
                    }
                    fixedPointValueA = (unsigned int)abs((int)fixedPointValueC);
                    imageHeightOrMathTerm = (sineValue & 0xffff0000) + cosineValue;
                    sineValue = fixedPointValueA & 0xffff;
                    fixedPointValueA = (unsigned int)(fixedPointIntermediate * sineValue +
                                                      ((int)fixedPointValueA >> 0x10) * imageHeightOrMathTerm +
                                                      ((int)(cosineValue * sineValue) >> 0x10));
                    if ((0 < (int)fixedPointValueC) != boolean_1) {
                        fixedPointValueA = -fixedPointValueA;
                    }
                    fixedPointValueC = (unsigned int)abs((int)transformedTopLeftX);
                    sineValue = fixedPointValueC & 0xffff;
                    fixedPointValueC = (unsigned int)(((int)(sineValue * cosineValue) >> 0x10) +
                                                      ((int)fixedPointValueC >> 0x10) * imageHeightOrMathTerm +
                                                      sineValue * fixedPointIntermediate);
                    if ((0 < (int)transformedTopLeftX) != boolean_1) {
                        fixedPointValueC = -fixedPointValueC;
                    }
                    sineValue = (unsigned int)abs((int)transformedTopRightX);
                    absoluteFixedPointValue = sineValue & 0xffff;
                    sineValue = (unsigned int)(((int)(cosineValue * absoluteFixedPointValue) >> 0x10) +
                                               ((int)sineValue >> 0x10) * imageHeightOrMathTerm +
                                               fixedPointIntermediate * absoluteFixedPointValue);
                    boolean_2 = (0 < (int)transformedTopRightX) ? 1 : 0;
                    transformedTopLeftX = fixedPointValueC;
                    transformedTopRightX = sineValue;
                    if (boolean_2 != boolean_1) {
                        transformedTopRightX = -sineValue;
                    }
                }
                fixedPointValueC = angleSample;
                if (scaleY != 0x10000) {
                    fixedPointValueC = (unsigned int)abs((int)transformedCornerY);
                    sineValue = (unsigned int)abs((int)scaleY);
                    imageHeightOrMathTerm = (int)sineValue >> 0x10;
                    cosineValue = sineValue & 0xffff;
                    fixedPointIntermediate = cosineValue + (sineValue & 0xffff0000);
                    sineValue = fixedPointValueC & 0xffff;
                    secondTransformedCornerY =
                        (unsigned int)(((int)fixedPointValueC >> 0x10) * fixedPointIntermediate +
                                       ((int)(cosineValue * sineValue) >> 0x10) + imageHeightOrMathTerm * sineValue);
                    boolean_1 = (0 < (int)scaleY) ? 1 : 0;
                    if ((0 < (int)transformedCornerY) != boolean_1) {
                        secondTransformedCornerY = -secondTransformedCornerY;
                    }
                    fixedPointValueC = (unsigned int)abs((int)angleSample);
                    sineValue = fixedPointValueC & 0xffff;
                    fixedPointValueC = (unsigned int)(((int)(cosineValue * sineValue) >> 0x10) +
                                                      ((int)fixedPointValueC >> 0x10) * fixedPointIntermediate +
                                                      imageHeightOrMathTerm * sineValue);
                    if ((0 < (int)angleSample) != boolean_1) {
                        fixedPointValueC = -fixedPointValueC;
                    }
                    angleSample = (unsigned int)abs((int)transformedBottomRightY);
                    sineValue = angleSample & 0xffff;
                    angleSample = (unsigned int)(((int)(cosineValue * sineValue) >> 0x10) +
                                                 ((int)angleSample >> 0x10) * fixedPointIntermediate +
                                                 imageHeightOrMathTerm * sineValue);
                    if ((0 < (int)transformedBottomRightY) != boolean_1) {
                        angleSample = -angleSample;
                    }
                    sineValue = (unsigned int)abs((int)transformedBottomRightY2);
                    sineValue =
                        (unsigned int)(((sineValue & 0xffff0000) + (sineValue & 0xffff)) * imageHeightOrMathTerm +
                                       ((int)sineValue >> 0x10) * cosineValue +
                                       ((int)((sineValue & 0xffff) * cosineValue) >> 0x10));
                    boolean_2 = (0 < (int)transformedBottomRightY2) ? 1 : 0;
                    transformedBottomRightY = angleSample;
                    transformedBottomRightY2 = sineValue;
                    if (boolean_2 != boolean_1) {
                        transformedBottomRightY2 = -sineValue;
                    }
                }
                if (spriteHorizontalFlipMask == 0) {
                    if (spriteFlags == 0) {
                        point_dc.xy.x = (int)((int)fixedPointValueA + screenOriginX) >> 0x10;
                        point_dc.xy.y = (int)((int)fixedPointValueC + screenOriginY) >> 0x10;
                        point_ec.xy.x = (int)((int)transformedCornerX + screenOriginX) >> 0x10;
                        point_ec.xy.y = (int)((int)secondTransformedCornerY + screenOriginY) >> 0x10;
                        point_f0.xy.x = (int)((int)transformedTopLeftX + screenOriginX) >> 0x10;
                        point_f0.xy.y = (int)((int)transformedBottomRightY + screenOriginY) >> 0x10;
                        point_e0.xy.x = (int)((int)transformedTopRightX + screenOriginX) >> 0x10;
                        point_e0.xy.y = (int)((int)transformedBottomRightY2 + screenOriginY) >> 0x10;
                    } else {
                        point_e0.xy.x = (int)((int)fixedPointValueA + screenOriginX) >> 0x10;
                        point_e0.xy.y = (int)((int)fixedPointValueC + screenOriginY) >> 0x10;
                        point_f0.xy.x = (int)((int)transformedCornerX + screenOriginX) >> 0x10;
                        point_f0.xy.y = (int)((int)secondTransformedCornerY + screenOriginY) >> 0x10;
                        point_ec.xy.x = (int)((int)transformedTopLeftX + screenOriginX) >> 0x10;
                        point_ec.xy.y = (int)((int)transformedBottomRightY + screenOriginY) >> 0x10;
                        point_dc.xy.x = (int)((int)transformedTopRightX + screenOriginX) >> 0x10;
                        point_dc.xy.y = (int)((int)transformedBottomRightY2 + screenOriginY) >> 0x10;
                    }
                } else if (spriteFlags == 0) {
                    point_ec.xy.x = (int)((int)fixedPointValueA + screenOriginX) >> 0x10;
                    point_ec.xy.y = (int)((int)fixedPointValueC + screenOriginY) >> 0x10;
                    point_dc.xy.x = (int)((int)transformedCornerX + screenOriginX) >> 0x10;
                    point_dc.xy.y = (int)((int)secondTransformedCornerY + screenOriginY) >> 0x10;
                    point_e0.xy.x = (int)((int)transformedTopLeftX + screenOriginX) >> 0x10;
                    point_e0.xy.y = (int)((int)transformedBottomRightY + screenOriginY) >> 0x10;
                    point_f0.xy.x = (int)((int)transformedTopRightX + screenOriginX) >> 0x10;
                    point_f0.xy.y = (int)((int)transformedBottomRightY2 + screenOriginY) >> 0x10;
                } else {
                    point_f0.xy.x = (int)((int)fixedPointValueA + screenOriginX) >> 0x10;
                    point_f0.xy.y = (int)((int)fixedPointValueC + screenOriginY) >> 0x10;
                    point_e0.xy.x = (int)((int)transformedCornerX + screenOriginX) >> 0x10;
                    point_e0.xy.y = (int)((int)secondTransformedCornerY + screenOriginY) >> 0x10;
                    point_dc.xy.x = (int)((int)transformedTopLeftX + screenOriginX) >> 0x10;
                    point_dc.xy.y = (int)((int)transformedBottomRightY + screenOriginY) >> 0x10;
                    point_ec.xy.x = (int)((int)transformedTopRightX + screenOriginX) >> 0x10;
                    point_ec.xy.y = (int)((int)transformedBottomRightY2 + screenOriginY) >> 0x10;
                }
                signed_1 = (short)point_e0.xy.x;
                if ((short)point_e0.xy.x <= (short)point_f0.xy.x) {
                    signed_1 = (short)point_f0.xy.x;
                }
                signed_3 = (short)point_dc.xy.x;
                if ((short)point_dc.xy.x <= (short)point_ec.xy.x) {
                    signed_3 = (short)point_ec.xy.x;
                }
                if (signed_1 <= signed_3) {
                    signed_1 = signed_3;
                }
                int clipMaxX = signed_1;
                signed_3 = (short)point_e0.xy.y;
                if ((short)point_f0.xy.y <= (short)point_e0.xy.y) {
                    signed_3 = (short)point_f0.xy.y;
                }
                signed_4 = (short)point_dc.xy.y;
                if ((short)point_ec.xy.y <= (short)point_dc.xy.y) {
                    signed_4 = (short)point_ec.xy.y;
                }
                if (signed_4 <= signed_3) {
                    signed_3 = signed_4;
                }
                int clipMinY = signed_3;
                signed_4 = (short)point_e0.xy.y;
                if ((short)point_e0.xy.y <= (short)point_f0.xy.y) {
                    signed_4 = (short)point_f0.xy.y;
                }
                signed_5 = (short)point_dc.xy.y;
                if ((short)point_dc.xy.y <= (short)point_ec.xy.y) {
                    signed_5 = (short)point_ec.xy.y;
                }
                if (signed_4 <= signed_5) {
                    signed_4 = signed_5;
                }
                int clipMaxY = signed_4;
                signed_5 = (short)point_e0.xy.x;
                if ((short)point_f0.xy.x <= (short)point_e0.xy.x) {
                    signed_5 = (short)point_f0.xy.x;
                }
                signed_2 = (short)point_dc.xy.x;
                if ((short)point_ec.xy.x <= (short)point_dc.xy.x) {
                    signed_2 = (short)point_ec.xy.x;
                }
                if (signed_2 <= signed_5) {
                    signed_5 = signed_2;
                }
                if ((((signed_5 < (gGraphicsViewportWidth > 0 ? gGraphicsViewportWidth : 0x140)) &&
                      (clipMaxX >= gGraphicsRenderMode)) &&
                     (clipMinY < 0xf0)) &&
                    (clipMaxY >= 0)) {
                    textureFormat = *(unsigned char *)(imageRecord + 4) & 3;
                    volatile int rasterWidth = *imageRecord >> 0x10;
                    imageHeightOrMathTerm = *imageHeightField >> 0x10;
                    // The object's colour is stored at byte offset 0xbc.
                    if (displayObject->gob_rect != 0) {
                        colorValue = displayObject->gob_rect;
                    } else {
                        colorValue = extra->color;
                    }
                    fixedPointValueA = graphics_resolve_sprite_modulation_color(colorValue);
                    gex::DirectTextureCursor direct_texture;
                    if ((*(unsigned char *)(imageRecord + 4) & 0x40) != 0) {
                        const auto slot = gex::byte_offset_ref<short>((char *)imageRecord + 0x12);
                        if (direct)
                            direct_texture.tile = gGobTextureCacheEntries + slot;
                        else
                            directTextureCursor = (unsigned short *)(gGobTextureCacheEntries + slot);
                    } else {
                        auto *asset = reinterpret_cast<unsigned char *>(imageRecord);
                        auto *cache = *(short *)(imageRecord + 7) ? image_operation(asset) : image_clean_one(asset);
                        if (direct)
                            direct_texture.image = cache;
                        else
                            linkedTextureCursor = cache;
                    }
                    if (textureFormat != 2) {
                        tileSelectPtr = tileOverride;
                        if (tileOverride == 0) {
                            tileSelectPtr = static_cast<void *>(extra->palette);
                        }
                        angleSample = select_tile_clean_one(tileSelectPtr,
                                                            tileOverride ? gex::palette_override_encoding(tileOverride)
                                                                         : VramPixelEncoding::little_endian);
                        tileSelection = (short)angleSample;
                    }
                    volatile unsigned int tileHeader =
                        fixedPointValueA | ((colorValue & 0x8080) ? 0x2e000000U : 0x2c000000U);
                    signed_1 = *spriteRegionCursor;
                    while (signed_1 != 0) {
                        int scratch[10];
                        tileCommand = direct ? scratch : reserve_draw_words(20);
                        tileCommand[1] = (int)tileHeader;
                        gex::byte_offset_ref<short>((char *)tileCommand + 14) =
                            direct && textureFormat == 2 ? 0 : tileSelection;
                        PackedPoint rowLeft0, rowRight0;
                        short u0 = spriteRegionCursor[2];
                        if (u0 == 0)
                            rowLeft0.packed = point_f0.packed;
                        else if (u0 == rasterWidth)
                            rowLeft0.packed = point_e0.packed;
                        else {
                            if (point_f0.xy.x == point_e0.xy.x)
                                point_54.xy.x = point_f0.xy.x;
                            else
                                point_54.xy.x =
                                    point_f0.xy.x + ((int)(point_e0.xy.x - point_f0.xy.x) * u0) / rasterWidth;
                            if (point_f0.xy.y == point_e0.xy.y)
                                point_54.xy.y = point_f0.xy.y;
                            else
                                point_54.xy.y =
                                    point_f0.xy.y + ((int)(point_e0.xy.y - point_f0.xy.y) * u0) / rasterWidth;
                            rowLeft0.packed = point_54.packed;
                        }
                        if (u0 == 0)
                            rowRight0.packed = point_ec.packed;
                        else if (u0 == rasterWidth)
                            rowRight0.packed = point_dc.packed;
                        else {
                            if (point_ec.xy.x == point_dc.xy.x)
                                point_50.xy.x = point_ec.xy.x;
                            else
                                point_50.xy.x =
                                    point_ec.xy.x + ((int)(point_dc.xy.x - point_ec.xy.x) * u0) / rasterWidth;
                            if (point_ec.xy.y == point_dc.xy.y)
                                point_50.xy.y = point_ec.xy.y;
                            else
                                point_50.xy.y =
                                    point_ec.xy.y + ((int)(point_dc.xy.y - point_ec.xy.y) * u0) / rasterWidth;
                            rowRight0.packed = point_50.packed;
                        }
                        short v0 = spriteRegionCursor[3];
                        if (v0 == 0)
                            tileCommand[2] = (int)rowRight0.packed;
                        else if (v0 == imageHeightOrMathTerm)
                            tileCommand[2] = (int)rowLeft0.packed;
                        else {
                            if (rowRight0.xy.x == rowLeft0.xy.x)
                                point_4c.xy.x = rowRight0.xy.x;
                            else
                                point_4c.xy.x = rowRight0.xy.x +
                                                ((int)(rowLeft0.xy.x - rowRight0.xy.x) * v0) / imageHeightOrMathTerm;
                            if (rowRight0.xy.y == rowLeft0.xy.y)
                                point_4c.xy.y = rowRight0.xy.y;
                            else
                                point_4c.xy.y = rowRight0.xy.y +
                                                ((int)(rowLeft0.xy.y - rowRight0.xy.y) * v0) / imageHeightOrMathTerm;
                            tileCommand[2] = (int)point_4c.packed;
                        }
                        PackedPoint rowLeft1, rowRight1;
                        int u1 = (int)spriteRegionCursor[2] + (int)*(unsigned char *)(spriteRegionCursor + 1);
                        if (u1 == 0)
                            rowLeft1.packed = point_f0.packed;
                        else if (u1 == rasterWidth)
                            rowLeft1.packed = point_e0.packed;
                        else {
                            if (point_f0.xy.x == point_e0.xy.x)
                                point_48.xy.x = point_f0.xy.x;
                            else
                                point_48.xy.x =
                                    point_f0.xy.x + ((int)(point_e0.xy.x - point_f0.xy.x) * u1) / rasterWidth;
                            if (point_f0.xy.y == point_e0.xy.y)
                                point_48.xy.y = point_f0.xy.y;
                            else
                                point_48.xy.y =
                                    point_f0.xy.y + ((int)(point_e0.xy.y - point_f0.xy.y) * u1) / rasterWidth;
                            rowLeft1.packed = point_48.packed;
                        }
                        if (u1 == 0)
                            rowRight1.packed = point_ec.packed;
                        else if (u1 == rasterWidth)
                            rowRight1.packed = point_dc.packed;
                        else {
                            if (point_ec.xy.x == point_dc.xy.x)
                                point_44.xy.x = point_ec.xy.x;
                            else
                                point_44.xy.x =
                                    point_ec.xy.x + ((int)(point_dc.xy.x - point_ec.xy.x) * u1) / rasterWidth;
                            if (point_ec.xy.y == point_dc.xy.y)
                                point_44.xy.y = point_ec.xy.y;
                            else
                                point_44.xy.y =
                                    point_ec.xy.y + ((int)(point_dc.xy.y - point_ec.xy.y) * u1) / rasterWidth;
                            rowRight1.packed = point_44.packed;
                        }
                        short v1 = spriteRegionCursor[3];
                        if (v1 == 0)
                            tileCommand[4] = (int)rowRight1.packed;
                        else if (v1 == imageHeightOrMathTerm)
                            tileCommand[4] = (int)rowLeft1.packed;
                        else {
                            if (rowRight1.xy.x == rowLeft1.xy.x)
                                point_40.xy.x = rowRight1.xy.x;
                            else
                                point_40.xy.x = rowRight1.xy.x +
                                                ((int)(rowLeft1.xy.x - rowRight1.xy.x) * v1) / imageHeightOrMathTerm;
                            if (rowRight1.xy.y == rowLeft1.xy.y)
                                point_40.xy.y = rowRight1.xy.y;
                            else
                                point_40.xy.y = rowRight1.xy.y +
                                                ((int)(rowLeft1.xy.y - rowRight1.xy.y) * v1) / imageHeightOrMathTerm;
                            tileCommand[4] = (int)point_40.packed;
                        }
                        PackedPoint rowLeft2, rowRight2;
                        short u2 = spriteRegionCursor[2];
                        if (u2 == 0)
                            rowLeft2.packed = point_f0.packed;
                        else if (u2 == rasterWidth)
                            rowLeft2.packed = point_e0.packed;
                        else {
                            if (point_f0.xy.x == point_e0.xy.x)
                                point_3c.xy.x = point_f0.xy.x;
                            else
                                point_3c.xy.x =
                                    point_f0.xy.x + ((int)(point_e0.xy.x - point_f0.xy.x) * u2) / rasterWidth;
                            if (point_f0.xy.y == point_e0.xy.y)
                                point_3c.xy.y = point_f0.xy.y;
                            else
                                point_3c.xy.y =
                                    point_f0.xy.y + ((int)(point_e0.xy.y - point_f0.xy.y) * u2) / rasterWidth;
                            rowLeft2.packed = point_3c.packed;
                        }
                        if (u2 == 0)
                            rowRight2.packed = point_ec.packed;
                        else if (u2 == rasterWidth)
                            rowRight2.packed = point_dc.packed;
                        else {
                            if (point_ec.xy.x == point_dc.xy.x)
                                point_38.xy.x = point_ec.xy.x;
                            else
                                point_38.xy.x =
                                    point_ec.xy.x + ((int)(point_dc.xy.x - point_ec.xy.x) * u2) / rasterWidth;
                            if (point_ec.xy.y == point_dc.xy.y)
                                point_38.xy.y = point_ec.xy.y;
                            else
                                point_38.xy.y =
                                    point_ec.xy.y + ((int)(point_dc.xy.y - point_ec.xy.y) * u2) / rasterWidth;
                            rowRight2.packed = point_38.packed;
                        }
                        int v2 = (int)spriteRegionCursor[3] +
                                 (int)gex::byte_offset_ref<unsigned char>((char *)spriteRegionCursor + 3);
                        if (v2 == 0)
                            tileCommand[6] = (int)rowRight2.packed;
                        else if (v2 == imageHeightOrMathTerm)
                            tileCommand[6] = (int)rowLeft2.packed;
                        else {
                            if (rowRight2.xy.x == rowLeft2.xy.x)
                                point_34.xy.x = rowRight2.xy.x;
                            else
                                point_34.xy.x = rowRight2.xy.x +
                                                ((int)(rowLeft2.xy.x - rowRight2.xy.x) * v2) / imageHeightOrMathTerm;
                            if (rowRight2.xy.y == rowLeft2.xy.y)
                                point_34.xy.y = rowRight2.xy.y;
                            else
                                point_34.xy.y = rowRight2.xy.y +
                                                ((int)(rowLeft2.xy.y - rowRight2.xy.y) * v2) / imageHeightOrMathTerm;
                            tileCommand[6] = (int)point_34.packed;
                        }
                        PackedPoint rowLeft3, rowRight3;
                        int u3 = (int)spriteRegionCursor[2] + (int)*(unsigned char *)(spriteRegionCursor + 1);
                        if (u3 == 0)
                            rowLeft3.packed = point_f0.packed;
                        else if (u3 == rasterWidth)
                            rowLeft3.packed = point_e0.packed;
                        else {
                            if (point_f0.xy.x == point_e0.xy.x)
                                point_30.xy.x = point_f0.xy.x;
                            else
                                point_30.xy.x =
                                    point_f0.xy.x + ((int)(point_e0.xy.x - point_f0.xy.x) * u3) / rasterWidth;
                            if (point_f0.xy.y == point_e0.xy.y)
                                point_30.xy.y = point_f0.xy.y;
                            else
                                point_30.xy.y =
                                    point_f0.xy.y + ((int)(point_e0.xy.y - point_f0.xy.y) * u3) / rasterWidth;
                            rowLeft3.packed = point_30.packed;
                        }
                        if (u3 == 0)
                            rowRight3.packed = point_ec.packed;
                        else if (u3 == rasterWidth)
                            rowRight3.packed = point_dc.packed;
                        else {
                            if (point_ec.xy.x == point_dc.xy.x)
                                point_2c.xy.x = point_ec.xy.x;
                            else
                                point_2c.xy.x =
                                    point_ec.xy.x + ((int)(point_dc.xy.x - point_ec.xy.x) * u3) / rasterWidth;
                            if (point_ec.xy.y == point_dc.xy.y)
                                point_2c.xy.y = point_ec.xy.y;
                            else
                                point_2c.xy.y =
                                    point_ec.xy.y + ((int)(point_dc.xy.y - point_ec.xy.y) * u3) / rasterWidth;
                            rowRight3.packed = point_2c.packed;
                        }
                        int v3 = (int)spriteRegionCursor[3] +
                                 (int)gex::byte_offset_ref<unsigned char>((char *)spriteRegionCursor + 3);
                        if (v3 == 0)
                            tileCommand[8] = (int)rowRight3.packed;
                        else if (v3 == imageHeightOrMathTerm)
                            tileCommand[8] = (int)rowLeft3.packed;
                        else {
                            if (rowRight3.xy.x == rowLeft3.xy.x)
                                point_28.xy.x = rowRight3.xy.x;
                            else
                                point_28.xy.x = rowRight3.xy.x +
                                                ((int)(rowLeft3.xy.x - rowRight3.xy.x) * v3) / imageHeightOrMathTerm;
                            if (rowRight3.xy.y == rowLeft3.xy.y)
                                point_28.xy.y = rowRight3.xy.y;
                            else
                                point_28.xy.y = rowRight3.xy.y +
                                                ((int)(rowLeft3.xy.y - rowRight3.xy.y) * v3) / imageHeightOrMathTerm;
                            tileCommand[8] = (int)point_28.packed;
                        }
                        // The command pool stores two 40-byte tiles. The backup source
                        // The source table uses 16-byte records; reading it as 4-byte integers corrupts the list links.
                        // wrote the image and texture bytes over their list links.
                        unsigned char *command = (unsigned char *)tileCommand;
                        if (direct) {
                            const auto *segment = reinterpret_cast<const unsigned char *>(spriteRegionCursor);
                            direct_texture.write_quad_texture(command, segment[2], segment[3], colorValue);
                            gex::draw_quad_payload(command, tileHeader, cameraOffsetX, cameraOffsetY, &direct_texture);
                            spriteRegionCursor += 4;
                            signed_1 = *spriteRegionCursor;
                            continue;
                        }
                        if ((*(unsigned char *)(imageRecord + 4) & 0x40) != 0) {
                            DirectTexture *tile = (DirectTexture *)directTextureCursor;
                            unsigned short mode = tile->mode;
                            if ((colorValue & 1) == 0)
                                mode |= 0x20;
                            *(unsigned short *)(command + 22) = mode;
                            gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag = *(unsigned short *)(command + 22);
                            command[12] = tile->u;
                            command[13] = tile->v;
                            directTextureCursor += 4;
                            command[20] = ((DirectTexture *)directTextureCursor)[-1].u +
                                          *(unsigned char *)(spriteRegionCursor + 1) - 1;
                            command[21] = ((DirectTexture *)directTextureCursor)[-1].v;
                            command[28] = ((DirectTexture *)directTextureCursor)[-1].u;
                            command[29] = ((DirectTexture *)directTextureCursor)[-1].v +
                                          gex::byte_offset_ref<unsigned char>((char *)spriteRegionCursor + 3) - 1;
                            command[36] = ((DirectTexture *)directTextureCursor)[-1].u +
                                          *(unsigned char *)(spriteRegionCursor + 1) - 1;
                            command[37] = ((DirectTexture *)directTextureCursor)[-1].v +
                                          gex::byte_offset_ref<unsigned char>((char *)spriteRegionCursor + 3) - 1;
                        } else {
                            DrawCacheEntry *tile = linkedTextureCursor;
                            unsigned short mode = tile->clut;
                            if ((colorValue & 1) == 0)
                                mode |= 0x20;
                            *(unsigned short *)(command + 22) = mode;
                            gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag = *(unsigned short *)(command + 22);
                            command[12] = tile->field12;
                            command[13] = tile->field13;
                            command[20] = tile->field12 + *(unsigned char *)(spriteRegionCursor + 1) - 1;
                            command[21] = tile->field13;
                            command[28] = tile->field12;
                            command[29] =
                                tile->field13 + gex::byte_offset_ref<unsigned char>((char *)spriteRegionCursor + 3) - 1;
                            command[36] = tile->field12 + *(unsigned char *)(spriteRegionCursor + 1) - 1;
                            command[37] =
                                tile->field13 + gex::byte_offset_ref<unsigned char>((char *)spriteRegionCursor + 3) - 1;
                            linkedTextureCursor = linkedTextureCursor->prev;
                        }

                        gex::store_native_u16(command + gex::kTexturedQuadOpacityOffset, 0);
                        *(QuadCommand *)(tileCommand + 10) = *(QuadCommand *)tileCommand;
                        command += 40;
                        if (cameraOffsetX != 0) {
                            *(short *)(command + 8) -= cameraOffsetX;
                            *(short *)(command + 16) -= cameraOffsetX;
                            *(short *)(command + 24) -= cameraOffsetX;
                            *(short *)(command + 32) -= cameraOffsetX;
                        }
                        if (cameraOffsetY != 0) {
                            *(short *)(command + 10) -= cameraOffsetY;
                            *(short *)(command + 18) -= cameraOffsetY;
                            *(short *)(command + 26) -= cameraOffsetY;
                            *(short *)(command + 34) -= cameraOffsetY;
                        }
                        spriteRegionCursor = spriteRegionCursor + 4;
                        *gGraphicsGraphicsQueueSpriteDrawPacketsTable = tile_packet_link(command);
                        gGraphicsGraphicsQueueSpriteDrawPacketsTable = reinterpret_cast<int *>(command);
                        signed_1 = *spriteRegionCursor;
                    }
                }
            }
            extra = *extra_cursor++;
        }
    }
    return;
}
