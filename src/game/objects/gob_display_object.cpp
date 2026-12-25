#include "gex/game/gob.h"
#include "gex/game/object.h"
#include "gex/engine/sprite_submit.h"
#include "gex/engine/palette_source.h"
#include "gex/engine/glob_runtime.h"
#include "gex/engine/render_api.h"
#include "gex/engine/sprite_image.h"
#include "gex/game/globals.h"
extern "C" GXObFrame *GOB_GetCurrentFrameOrReset(GXObject *);
extern "C" void GOB_DisplayObject(GXObject *object) {
    GXObFrame *sprite = GOB_GetCurrentFrameOrReset(object);
    if (!sprite)
        return;
    unsigned int objectColour = object->gob_rect;
    void *decodedObjectPalette = object->plut();
    int worldX = object->gob_xpos, worldY = object->gob_ypos;
    int renderX, renderY;
    gex_resolve_rider_render_position(object, renderX, renderY);
    int screenX = renderX - gLevelM1PlayLevelStateFlag + (gRenderCameraOffsetX << 16);
    int screenY = renderY - gLevelM1PlayLevelStateFlagSlot3;
    short offsetX, offsetY;
    if ((object->gob_flags2 & 0x01000000) == 0 && object->gob_lastDrawFrame - gGameFrameCounter == -1) {
        int delta = worldX - object->gob_lastDrawX;
        if (delta < 0)
            delta += 0x10000;
        offsetX = (short)(delta >> 17) - gCameraPreviousFrameXPosition;
        delta = worldY - object->gob_lastDrawY;
        if (delta < 0)
            delta += 0x10000;
        offsetY = (short)(delta >> 17) - gGraphicsTilesStateFlagSlot3;
        int absY = offsetY < 0 ? -offsetY : offsetY, absX = offsetX < 0 ? -offsetX : offsetX;
        if (absY + absX > 0x64) {
            offsetX = 0;
            offsetY = 0;
        }
    } else {
        offsetX = 0;
        offsetY = 0;
    }
    {
        GlobExtra **celList = sprite->extras;
        for (;;) {
            GlobExtra *celEntry = *celList++;
            if (!celEntry)
                return;
            auto *cel = celEntry->image;
            const auto image = gex::read_sprite_image_header(cel);
            unsigned int celFlags = celEntry->flags;
            unsigned int objectFlags = object->gob_flags;
            int width = image.width, height = image.height;
            if (gex::archive_half(cel + 20) == 0)
                continue;
            unsigned int packedOffset = celEntry->offset;
            int x = (celFlags & 0x80000000) == 0 ? image.x_offset : width - image.x_offset;
            if ((objectFlags & 0x80000000) == 0)
                x += (packedOffset & 0xffff0000) + screenX;
            else
                x = (screenX - x) - (packedOffset & 0xffff0000);
            unsigned int combinedFlags = objectFlags ^ celFlags;
            const int viewportLeftFixed = gGraphicsRenderMode << 16;
            const int viewportRightFixed = (gGraphicsViewportWidth > 0 ? gGraphicsViewportWidth : 320) << 16;
            if (combinedFlags & 0x80000000) {
                if (x < viewportLeftFixed || x - width >= viewportRightFixed)
                    continue;
            } else {
                if (width + x < viewportLeftFixed || x >= viewportRightFixed)
                    continue;
            }
            int y = (celFlags & 0x40000000) == 0 ? image.y_offset : height - image.y_offset;
            if ((objectFlags & 0x40000000) == 0)
                y += packedOffset * 0x10000 + screenY;
            else
                y = (screenY - y) + packedOffset * -0x10000;
            if (combinedFlags & 0x40000000) {
                if (y < 0 || y - height >= 0xf00000)
                    continue;
            } else {
                if (height + y < 0 || y >= 0xf00000)
                    continue;
            }
            unsigned int palette = objectColour ? objectColour : celEntry->color;
            void *colour = decodedObjectPalette ? decodedObjectPalette : celEntry->palette;
            graphics_operation_primary((char *)cel, (short)(x >> 16), (short)(y >> 16), colour, palette, combinedFlags,
                                       offsetX, offsetY,
                                       decodedObjectPalette ? gex::palette_override_encoding(decodedObjectPalette)
                                                            : VramPixelEncoding::little_endian);
        }
    }
}
