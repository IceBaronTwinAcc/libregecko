#include "gex/engine/globals.h"
#include "gex/engine/image_cache.h"
#include "gex/engine/render_api.h"
#include "gex/engine/render_commands.h"
#include "gex/engine/render_records.h"
#include "gex/engine/unaligned.h"
#include "gex/game/gob.h"
#include "gex/game/object.h"
#include "gex/engine/palette_source.h"
#include "gex/engine/tile_packet_links.h"
#include "gex/game/globals.h"
#include "gex/engine/direct_draw.h"
#include "gex/engine/glob_runtime.h"
extern "C" int abs(int);

typedef unsigned char byte;
typedef unsigned short ushort;
typedef unsigned int uint;
struct struct_select_tile_ptr {
    int value;
};

struct M1Tile {
    uint mt_image;
    uint mt_plut;
    uint mt_pixc;
};
struct M1TileTable {
    int mtt_tileID;
    M1Tile mtt_tile;
};
static_assert(sizeof(M1TileTable) == 16, "fixed scaled-sprite packet layout");
extern "C" {

unsigned char gGraphicsTexturedQuadAlpha = 255;

GXObFrame *GOB_GetCurrentFrameOrReset(GXObject *);
uint graphics_resolve_sprite_modulation_color(uint);
DrawCacheEntry *image_clean_one(unsigned char *);
DrawCacheEntry *image_operation(unsigned char *);

void graphics_operation_secondary(GXObject *object) {
    ushort *textureModeSlot;
    [[maybe_unused]] short *unusedShortPointer;
    byte imageFlags;
    uint scaleX;
    uint scaleY;
    struct_select_tile_ptr *tileOverride;
    ImageStruct *imageStruct;
    uint packedOffset;
    int volatile imageWidthFixed;
    int volatile imageHeightFixed;
    short signed_1;
    ushort texturePageMode;
    int screenOriginX;
    int screenOriginY;
    uint scaledValue;
    uint scaleParts;
    struct_select_tile_ptr *tileSelectPtr;
    uint fractionalScale;
    int fixedPointResult;
    uint drawFlagBit;
    uint drawFlags;
    int fixedPointProduct;
    uint fractionalDistance;
    short *imageSegmentCursor;
    M1TileTable *tileCommand;
    uint *packetPointer;
    uint coordinateDelta;
    [[maybe_unused]] ushort **unusedTexturePointer;
    short tileSelection;
    short cameraOffsetX;
    short cameraOffsetY;
    int screenLeft;
    int screenTop;
    DrawCacheEntry *imageDataCursor;
    int screenRight;
    int screenBottom;
    ushort *textureRecordCursor;
    [[maybe_unused]] int *unusedHeightPointer;
    uint drawColor;

    if (gGraphicsTexturedQuadAlpha == 0)
        return;
    scaleX = object->gob_xScale;
    scaleY = object->gob_yScale;
    if ((scaleX == 0x10000) && (scaleY == 0x10000)) {
        GOB_DisplayObject(object);
        return;
    }
    auto *currentFrame = GOB_GetCurrentFrameOrReset(object);
    if (currentFrame == 0)
        return;
    int renderX, renderY;
    gex_resolve_rider_render_position(object, renderX, renderY);
    screenOriginX = renderX - gLevelM1PlayLevelStateFlag + (gRenderCameraOffsetX << 16);
    screenOriginY = renderY - gLevelM1PlayLevelStateFlagSlot3;
    // Snap scaled-sprite origins to whole pixels so sub-pixel motion (e.g. wavy menu text)
    // cannot flip (screenBottom - screenTop) or (screenRight - screenLeft) by +/-1 px.
    screenOriginX = static_cast<int>(static_cast<unsigned>(screenOriginX + 0x8000) & ~0xffffu);
    screenOriginY = static_cast<int>(static_cast<unsigned>(screenOriginY + 0x8000) & ~0xffffu);
    tileOverride = static_cast<struct_select_tile_ptr *>(object->plut());
    if (((object->gob_flags2 & 0x1000000U) == 0) && (object->gob_lastDrawFrame - gGameFrameCounter == -1)) {
        fixedPointResult = object->gob_xpos - object->gob_lastDrawX;
        if (fixedPointResult < 0)
            fixedPointResult += 0x10000;
        cameraOffsetX = (short)(fixedPointResult >> 0x11) - gCameraPreviousFrameXPosition;
        fixedPointResult = object->gob_ypos - object->gob_lastDrawY;
        if (fixedPointResult < 0)
            fixedPointResult += 0x10000;
        cameraOffsetY = (short)(fixedPointResult >> 0x11) - gGraphicsTilesStateFlagSlot3;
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
            imageStruct = reinterpret_cast<ImageStruct *>(extra->image);
            imageSegmentCursor = &imageStruct->field_0x14_Image;
            if (*imageSegmentCursor != 0) {
                drawFlags = object->gob_flags >> 2;
                drawFlagBit = extra->flags;
                packedOffset = extra->offset;
                drawFlags |= drawFlagBit;
                if ((drawFlags & 0x80000000) == 0)
                    screenLeft = imageStruct->x_offset;
                else
                    screenLeft = imageStruct->width - imageStruct->x_offset;
                if ((drawFlags & 0x40000000) == 0)
                    screenTop = imageStruct->y_offset;
                else
                    screenTop = imageStruct->height - imageStruct->y_offset;
                if ((drawFlags & 0x20000000) == 0)
                    screenLeft += (packedOffset & 0xffff0000) + screenOriginX;
                else
                    screenLeft = screenOriginX - screenLeft - (packedOffset & 0xffff0000);
                if ((drawFlags & 0x10000000) == 0)
                    screenTop += static_cast<int>(packedOffset) * 0x10000 + screenOriginY;
                else
                    screenTop = screenOriginY - screenTop + static_cast<int>(packedOffset) * -0x10000;
                drawFlags ^= drawFlags * 4;
                drawFlagBit = drawFlags & 0x80000000;
                if (drawFlagBit == 0)
                    screenRight = screenLeft + imageStruct->width;
                else {
                    screenRight = screenLeft;
                    screenLeft -= imageStruct->width;
                }
                drawFlags &= 0x40000000;
                if (drawFlags == 0)
                    screenBottom = screenTop + imageStruct->height;
                else {
                    screenBottom = screenTop;
                    screenTop -= imageStruct->height;
                }
                unusedHeightPointer = &imageStruct->height;
                if (scaleX != 0x10000) {
                    coordinateDelta = screenLeft - screenOriginX;
                    scaledValue = (coordinateDelta ^ (int)coordinateDelta >> 0x1f) - ((int)coordinateDelta >> 0x1f);
                    scaleParts = (scaleX ^ (int)scaleX >> 0x1f) - ((int)scaleX >> 0x1f);
                    fractionalScale = scaleParts & 0xffff;
                    fixedPointProduct = (scaleParts & 0xffff0000) + fractionalScale;
                    fractionalDistance = scaledValue & 0xffff;
                    fixedPointResult = ((int)scaledValue >> 0x10) * fixedPointProduct +
                                       ((int)(fractionalScale * fractionalDistance) >> 0x10) +
                                       ((int)scaleParts >> 0x10) * fractionalDistance;
                    if ((0 < (int)coordinateDelta) != (0 < (int)scaleX))
                        screenLeft = (screenOriginX - fixedPointResult) >> 0x10;
                    else
                        screenLeft = (screenOriginX + fixedPointResult) >> 0x10;
                    coordinateDelta = screenRight - screenOriginX;
                    scaledValue = (coordinateDelta ^ (int)coordinateDelta >> 0x1f) - ((int)coordinateDelta >> 0x1f);
                    fractionalDistance = scaledValue & 0xffff;
                    screenRight = ((int)(fractionalScale * fractionalDistance) >> 0x10) +
                                  ((int)scaledValue >> 0x10) * fixedPointProduct +
                                  ((int)scaleParts >> 0x10) * fractionalDistance;
                    if ((0 < (int)coordinateDelta) == (0 < (int)scaleX))
                        screenRight += screenOriginX;
                    else
                        screenRight = screenOriginX - screenRight;
                } else {
                    screenLeft >>= 0x10;
                }

                screenRight >>= 0x10;
                fixedPointResult = screenRight;
                if (scaleY != 0x10000) {
                    scaledValue = screenTop - screenOriginY;
                    scaleParts = (scaledValue ^ (int)scaledValue >> 0x1f) - ((int)scaledValue >> 0x1f);
                    fractionalScale = (scaleY ^ (int)scaleY >> 0x1f) - ((int)scaleY >> 0x1f);
                    fractionalDistance = scaleParts & 0xffff;
                    coordinateDelta = fractionalScale & 0xffff;
                    fixedPointProduct = ((int)fractionalScale >> 0x10) * fractionalDistance +
                                        ((fractionalScale & 0xffff0000) + coordinateDelta) * ((int)scaleParts >> 0x10) +
                                        ((int)(coordinateDelta * fractionalDistance) >> 0x10);
                    if ((0 < (int)scaledValue) != (0 < (int)scaleY))
                        screenTop = (screenOriginY - fixedPointProduct) >> 0x10;
                    else
                        screenTop = (screenOriginY + fixedPointProduct) >> 0x10;
                    scaleParts = screenBottom - screenOriginY;
                    scaledValue = (scaleParts ^ (int)scaleParts >> 0x1f) - ((int)scaleParts >> 0x1f);
                    fixedPointProduct =
                        ((scaledValue & 0xffff0000) + (scaledValue & 0xffff)) * ((int)fractionalScale >> 0x10) +
                        ((int)scaledValue >> 0x10) * coordinateDelta +
                        ((int)(coordinateDelta * (scaledValue & 0xffff)) >> 0x10);
                    if ((0 < (int)scaleParts) == (0 < (int)scaleY))
                        screenBottom = (fixedPointProduct + screenOriginY) >> 0x10;
                    else
                        screenBottom = (screenOriginY - fixedPointProduct) >> 0x10;
                } else {
                    screenTop >>= 0x10;
                    screenBottom >>= 0x10;
                }

                fixedPointProduct = screenTop;
                const int viewportRight = gGraphicsViewportWidth > 0 ? gGraphicsViewportWidth : 320;
                if ((((screenLeft < viewportRight) && (screenRight >= gGraphicsRenderMode)) && (screenTop < 240)) &&
                    (screenBottom >= 0)) {
                    imageFlags = imageStruct->field16_0x10;
                    imageWidthFixed = imageStruct->width;
                    imageHeightFixed = imageStruct->height;
                    drawColor = object->gob_rect;
                    if (!drawColor)
                        drawColor = extra->color;
                    scaledValue = graphics_resolve_sprite_modulation_color(drawColor);
                    if (!drawFlagBit) {
                        if (drawFlags) {
                            int t = screenTop;
                            screenTop = screenBottom;
                            screenBottom = t;
                        }
                    } else {
                        int t = screenRight;
                        screenRight = screenLeft;
                        screenLeft = t;
                        if (drawFlags) {
                            int q = screenTop;
                            screenTop = screenBottom;
                            screenBottom = q;
                        }
                    }
                    gex::DirectTextureCursor direct_texture;
                    if (!(imageStruct->field16_0x10 & 0x40)) {
                        auto *asset = reinterpret_cast<unsigned char *>(imageStruct);
                        auto *cache = imageStruct->field24_0x1c ? image_operation(asset) : image_clean_one(asset);
                        if (direct)
                            direct_texture.image = cache;
                        else
                            imageDataCursor = cache;
                    } else if (direct) {
                        direct_texture.tile = gGobTextureCacheEntries + imageStruct->field_0x12_CacheSlotNumber;
                    } else
                        textureRecordCursor = reinterpret_cast<ushort *>(gGobTextureCacheEntries +
                                                                         imageStruct->field_0x12_CacheSlotNumber);
                    if ((imageFlags & 3) != 2) {
                        tileSelectPtr = tileOverride;
                        if (!tileSelectPtr)
                            tileSelectPtr = reinterpret_cast<struct_select_tile_ptr *>(extra->palette);
                        drawFlagBit = select_tile_clean_one(tileSelectPtr,
                                                            tileOverride ? gex::palette_override_encoding(tileOverride)
                                                                         : VramPixelEncoding::little_endian);
                        tileSelection = (short)drawFlagBit;
                    }
                    if (*imageSegmentCursor)
                        do {
                            M1TileTable scratch[3];
                            tileCommand = direct ? scratch : reinterpret_cast<M1TileTable *>(reserve_draw_words(20));
                            tileCommand->mtt_tile.mt_image =
                                (scaledValue | ((-(uint)((drawColor & 0x8080) == 0) & 0xfe000000) + 0x2e000000));
                            gex::byte_offset_ref<short>((char *)&tileCommand->mtt_tile.mt_pixc + 2) =
                                direct && (imageFlags & 3) == 2 ? 0 : tileSelection;
                            signed_1 = (short)(((int)imageSegmentCursor[2] * (screenRight - screenLeft)) /
                                               (imageWidthFixed >> 16)) +
                                       (short)screenLeft;
                            *(short *)&tileCommand[1].mtt_tile.mt_plut = signed_1;
                            *(short *)&tileCommand->mtt_tile.mt_plut = signed_1;
                            signed_1 =
                                (short)((int)(((uint) * (byte *)(imageSegmentCursor + 1) + (int)imageSegmentCursor[2]) *
                                              (screenRight - screenLeft)) /
                                        (imageWidthFixed >> 16)) +
                                (short)screenLeft;
                            *(short *)&tileCommand[2].mtt_tileID = signed_1;
                            *(short *)&tileCommand[1].mtt_tileID = signed_1;
                            signed_1 = (short)(((int)imageSegmentCursor[3] * (screenBottom - screenTop)) /
                                               (imageHeightFixed >> 16)) +
                                       (short)screenTop;
                            gex::byte_offset_ref<short>((char *)&tileCommand[1].mtt_tileID + 2) = signed_1;
                            gex::byte_offset_ref<short>((char *)&tileCommand->mtt_tile.mt_plut + 2) = signed_1;
                            signed_1 = (short)((int)(((uint)gex::byte_offset_ref<byte>((char *)imageSegmentCursor + 3) +
                                                      (int)imageSegmentCursor[3]) *
                                                     (screenBottom - screenTop)) /
                                               (imageHeightFixed >> 16)) +
                                       (short)screenTop;
                            gex::byte_offset_ref<short>((char *)&tileCommand[2].mtt_tileID + 2) = signed_1;
                            gex::byte_offset_ref<short>((char *)&tileCommand[1].mtt_tile.mt_plut + 2) = signed_1;
                            if (direct) {
                                const auto *segment = reinterpret_cast<const byte *>(imageSegmentCursor);
                                direct_texture.write_quad_texture(tileCommand, segment[2], segment[3], drawColor);
                                gex::draw_quad_payload(tileCommand, tileCommand->mtt_tile.mt_image, cameraOffsetX,
                                                       cameraOffsetY, &direct_texture);
                                imageSegmentCursor += 4;
                                continue;
                            }
                            if (!(imageStruct->field16_0x10 & 0x40)) {
                                textureModeSlot = (ushort *)((char *)&tileCommand[1].mtt_tile.mt_image + 2);
                                texturePageMode = imageDataCursor->clut;
                                if (!(drawColor & 1))
                                    texturePageMode |= 0x20;
                                *textureModeSlot = texturePageMode;
                                gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag = *textureModeSlot;
                                byte u = imageDataCursor->field12;
                                byte v = imageDataCursor->field13;
                                *(byte *)&tileCommand->mtt_tile.mt_pixc = u;
                                gex::byte_offset_ref<byte>((char *)&tileCommand->mtt_tile.mt_pixc + 1) = v;
                                *(byte *)&tileCommand[1].mtt_tile.mt_image =
                                    *(byte *)(imageSegmentCursor + 1) + u - 1;
                                gex::byte_offset_ref<byte>((char *)&tileCommand[1].mtt_tile.mt_image + 1) = v;
                                *(byte *)&tileCommand[1].mtt_tile.mt_pixc = u;
                                gex::byte_offset_ref<byte>((char *)&tileCommand[1].mtt_tile.mt_pixc + 1) =
                                    gex::byte_offset_ref<byte>((char *)imageSegmentCursor + 3) + v - 1;
                                *(byte *)&tileCommand[2].mtt_tile.mt_image =
                                    *(byte *)(imageSegmentCursor + 1) + u - 1;
                                gex::byte_offset_ref<byte>((char *)&tileCommand[2].mtt_tile.mt_image + 1) =
                                    gex::byte_offset_ref<byte>((char *)imageSegmentCursor + 3) + v - 1;
                                imageDataCursor = imageDataCursor->prev;
                            } else {
                                ushort page = textureRecordCursor[0];
                                byte u = ((byte *)textureRecordCursor)[2];
                                byte v = ((byte *)textureRecordCursor)[3];
                                byte right = u + ((byte *)imageSegmentCursor)[2] - 1;
                                byte bottom = v + ((byte *)imageSegmentCursor)[3] - 1;
                                if (!(drawColor & 1))
                                    page |= 0x20;
                                *(ushort *)((byte *)tileCommand + 22) = page;
                                gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag = page;
                                ((byte *)tileCommand)[12] = u;
                                ((byte *)tileCommand)[13] = v;
                                ((byte *)tileCommand)[20] = right;
                                ((byte *)tileCommand)[21] = v;
                                ((byte *)tileCommand)[28] = u;
                                ((byte *)tileCommand)[29] = bottom;
                                ((byte *)tileCommand)[36] = right;
                                ((byte *)tileCommand)[37] = bottom;
                                textureRecordCursor += 4;
                            }
                            gex::store_native_u16(reinterpret_cast<unsigned char *>(tileCommand) +
                                                      gex::kTexturedQuadOpacityOffset,
                                                  gGraphicsTexturedQuadAlpha < 255 ? gGraphicsTexturedQuadAlpha : 0);
                            packetPointer = &tileCommand[2].mtt_tile.mt_plut;
                            *(QuadPacket *)packetPointer = *(const QuadPacket *)tileCommand;
                            if (cameraOffsetX) {
                                *(short *)&tileCommand[3].mtt_tileID -= cameraOffsetX;
                                *(short *)&tileCommand[3].mtt_tile.mt_plut -= cameraOffsetX;
                                *(short *)&tileCommand[4].mtt_tileID -= cameraOffsetX;
                                *(short *)&tileCommand[4].mtt_tile.mt_plut -= cameraOffsetX;
                            }
                            if (cameraOffsetY) {
                                gex::byte_offset_ref<short>((char *)&tileCommand[3].mtt_tileID + 2) -= cameraOffsetY;
                                gex::byte_offset_ref<short>((char *)&tileCommand[3].mtt_tile.mt_plut + 2) -=
                                    cameraOffsetY;
                                gex::byte_offset_ref<short>((char *)&tileCommand[4].mtt_tileID + 2) -= cameraOffsetY;
                                gex::byte_offset_ref<short>((char *)&tileCommand[4].mtt_tile.mt_plut + 2) -=
                                    cameraOffsetY;
                            }
                            imageSegmentCursor += 4;
                            *gGraphicsGraphicsQueueSpriteDrawPacketsTable = tile_packet_link(packetPointer);
                            gGraphicsGraphicsQueueSpriteDrawPacketsTable = reinterpret_cast<int *>(packetPointer);
                        } while (*imageSegmentCursor);
                }
            }
            extra = *extra_cursor++;
        }
    }
}
}
