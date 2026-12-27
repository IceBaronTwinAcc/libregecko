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
#include "gex/engine/sprite_image.h"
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
    const byte *imageSegmentCursor;
    M1TileTable *tileCommand;
    uint *packetPointer;
    uint coordinateDelta;
    [[maybe_unused]] ushort **unusedTexturePointer;
    short tileSelection = 0;
    short cameraOffsetX;
    short cameraOffsetY;
    int screenLeft;
    int screenTop;
    DrawCacheEntry *imageDataCursor;
    int screenRight;
    int screenBottom;
    const ImageCacheEntry *textureRecordCursor;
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
            const auto image = gex::read_sprite_image_header(extra->image);
            imageSegmentCursor = extra->image + 20;
            if (gex::archive_half(imageSegmentCursor) != 0) {
                drawFlags = object->gob_flags >> 2;
                drawFlagBit = extra->flags;
                packedOffset = extra->offset;
                drawFlags |= drawFlagBit;
                if ((drawFlags & 0x80000000) == 0)
                    screenLeft = image.x_offset;
                else
                    screenLeft = image.width - image.x_offset;
                if ((drawFlags & 0x40000000) == 0)
                    screenTop = image.y_offset;
                else
                    screenTop = image.height - image.y_offset;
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
                    screenRight = screenLeft + image.width;
                else {
                    screenRight = screenLeft;
                    screenLeft -= image.width;
                }
                drawFlags &= 0x40000000;
                if (drawFlags == 0)
                    screenBottom = screenTop + image.height;
                else {
                    screenBottom = screenTop;
                    screenTop -= image.height;
                }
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
                    imageFlags = image.flags;
                    imageWidthFixed = image.width;
                    imageHeightFixed = image.height;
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
                    if (!(image.flags & 0x40)) {
                        auto *cache = image.expanded ? image_operation(extra->image) : image_clean_one(extra->image);
                        if (direct)
                            direct_texture.image = cache;
                        else
                            imageDataCursor = cache;
                    } else if (direct) {
                        direct_texture.tile = gGobTextureCacheEntries + image.cache_slot;
                    } else
                        textureRecordCursor = gGobTextureCacheEntries + image.cache_slot;
                    if ((imageFlags & 3) != 2) {
                        tileSelectPtr = tileOverride;
                        if (!tileSelectPtr)
                            tileSelectPtr = reinterpret_cast<struct_select_tile_ptr *>(extra->palette);
                        drawFlagBit = select_tile_clean_one(tileSelectPtr,
                                                            tileOverride ? gex::palette_override_encoding(tileOverride)
                                                                         : VramPixelEncoding::little_endian);
                        tileSelection = (short)drawFlagBit;
                    }
                    if (gex::archive_half(imageSegmentCursor))
                        do {
                            const auto segment = gex::read_sprite_image_segment(imageSegmentCursor);
                            M1TileTable scratch[3];
                            tileCommand = direct ? scratch : reinterpret_cast<M1TileTable *>(reserve_draw_words(20));
                            const auto packet_color =
                                scaledValue | ((-(uint)((drawColor & 0x8080) == 0) & 0xfe000000) + 0x2e000000);
                            gex::set_packet_color(*reinterpret_cast<gex::TexturedQuadCommand *>(tileCommand),
                                                  packet_color);
                            gex::byte_offset_ref<short>((char *)&tileCommand->mtt_tile.mt_pixc + 2) =
                                direct && (imageFlags & 3) == 2 ? 0 : tileSelection;
                            signed_1 =
                                (short)(((int)segment.x * (screenRight - screenLeft)) / (imageWidthFixed >> 16)) +
                                (short)screenLeft;
                            *(short *)&tileCommand[1].mtt_tile.mt_plut = signed_1;
                            *(short *)&tileCommand->mtt_tile.mt_plut = signed_1;
                            signed_1 =
                                (short)((int)(((uint)segment.width + (int)segment.x) * (screenRight - screenLeft)) /
                                        (imageWidthFixed >> 16)) +
                                (short)screenLeft;
                            *(short *)&tileCommand[2].mtt_tileID = signed_1;
                            *(short *)&tileCommand[1].mtt_tileID = signed_1;
                            signed_1 =
                                (short)(((int)segment.y * (screenBottom - screenTop)) / (imageHeightFixed >> 16)) +
                                (short)screenTop;
                            gex::byte_offset_ref<short>((char *)&tileCommand[1].mtt_tileID + 2) = signed_1;
                            gex::byte_offset_ref<short>((char *)&tileCommand->mtt_tile.mt_plut + 2) = signed_1;
                            signed_1 =
                                (short)((int)(((uint)segment.height + (int)segment.y) * (screenBottom - screenTop)) /
                                        (imageHeightFixed >> 16)) +
                                (short)screenTop;
                            gex::byte_offset_ref<short>((char *)&tileCommand[2].mtt_tileID + 2) = signed_1;
                            gex::byte_offset_ref<short>((char *)&tileCommand[1].mtt_tile.mt_plut + 2) = signed_1;
                            if (direct) {
                                direct_texture.write_quad_texture(tileCommand, segment.width, segment.height,
                                                                  drawColor);
                                gex::draw_quad_payload(tileCommand, packet_color, cameraOffsetX, cameraOffsetY,
                                                       &direct_texture, gGraphicsTexturedQuadAlpha);
                                imageSegmentCursor += 8;
                                continue;
                            }
                            if (!(image.flags & 0x40)) {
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
                                *(byte *)&tileCommand[1].mtt_tile.mt_image = segment.width + u - 1;
                                gex::byte_offset_ref<byte>((char *)&tileCommand[1].mtt_tile.mt_image + 1) = v;
                                *(byte *)&tileCommand[1].mtt_tile.mt_pixc = u;
                                gex::byte_offset_ref<byte>((char *)&tileCommand[1].mtt_tile.mt_pixc + 1) =
                                    segment.height + v - 1;
                                *(byte *)&tileCommand[2].mtt_tile.mt_image = segment.width + u - 1;
                                gex::byte_offset_ref<byte>((char *)&tileCommand[2].mtt_tile.mt_image + 1) =
                                    segment.height + v - 1;
                                imageDataCursor = imageDataCursor->prev;
                            } else {
                                const auto id = static_cast<uint32_t>(textureRecordCursor++->id);
                                ushort page = static_cast<ushort>(id);
                                byte u = static_cast<byte>(id >> 16);
                                byte v = static_cast<byte>(id >> 24);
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
                            imageSegmentCursor += 8;
                            *gGraphicsGraphicsQueueSpriteDrawPacketsTable = tile_packet_link(packetPointer);
                            gGraphicsGraphicsQueueSpriteDrawPacketsTable = reinterpret_cast<int *>(packetPointer);
                        } while (gex::archive_half(imageSegmentCursor));
                }
            }
            extra = *extra_cursor++;
        }
    }
}
}
