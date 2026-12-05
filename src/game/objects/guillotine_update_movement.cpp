#include "gex/game/tile_attribute.h"
#include "gex/game/object.h"
#include "gex/game/level_state.h"
#include "gex/game/level_blocks.h"
#include "gex/engine/level_api.h"
#include "gex/game/collision_api.h"
#include "gex/game/object_api.h"
#include "gex/game/globals.h"
#include "gex/engine/glob_runtime.h"

extern "C" {

void guillotine_update_movement(GXObject *gob, int dy) {
    GXObFrame *frame;
    int isFlipped;
    int top;
    int bottom;
    unsigned int right;
    unsigned int left;
    unsigned int upRight;
    unsigned int upLeft;
    int contour;
    int hotspotX;
    int hotspotY;
    unsigned int type;
    unsigned int blockRight;
    unsigned int blockLeft;
    unsigned int px;
    gob->gob_ypos += dy;
    gob->gob_flags2 &= ~0x800000;
    if ((gob->gob_flags2 & 0x80) && GOB_GetHotSpot(reinterpret_cast<GXObject *>(gob), 0, 0, &hotspotX, &hotspotY)) {
        gob->gob_xpos += hotspotX;
        gob->gob_ypos += hotspotY;
    }
    if ((gob->gob_flags & 0x20000) && !(gob->gob_flags2 & 0x400)) {
        frame = GOB_GetCurrentFrameWithDefault(gob);
        isFlipped = gob->gob_flags & 0x40000000;
        if (isFlipped)
            top = -static_cast<int32_t>(frame->word12);
        else
            top = static_cast<int32_t>(frame->word4);
        if (isFlipped)
            bottom = -static_cast<int32_t>(frame->word4);
        else
            bottom = static_cast<int32_t>(frame->word12);
        right = gex::tile_attribute_table()[M1_GetBlockAttributeIDAtPos(gBlockAnims, gob->gob_xpos + 0x100000,
                                                                        gob->gob_ypos)]
                    .flags;
        left = gex::tile_attribute_table()[M1_GetBlockAttributeIDAtPos(gBlockAnims, gob->gob_xpos - 0x100000,
                                                                       gob->gob_ypos)]
                   .flags;
        if (!(right & 0x800000) && !(left & 0x800000))
            gob->gob_flags2 |= 0x800000;
        if (collision_check_landing_at_current_position(gob)) {
            if ((gob->gob_flags & 0x20000) && !(gob->gob_flags & 0x1f000000)) {
                type =
                    gex::tile_attribute_table()[M1_GetBlockAttributeIDAtPos(gBlockAnims, gob->gob_xpos, gob->gob_ypos)]
                        .flags &
                    0xf000000;
                if (type == 0x4000000)
                    gob->gob_flags = (gob->gob_flags & 0xeaffffff) | 0xa000000;
                else if (type == 0x8000000)
                    gob->gob_flags = (gob->gob_flags & 0xe9ffffff) | 0x9000000;
                else
                    gob->gob_flags = (gob->gob_flags & 0xe4ffffff) | 0x4000000;
            }
        } else if (dy < 0) {
            frame = GOB_GetCurrentFrameWithDefault(gob);
            if (gob->gob_flags & 0x40000000)
                top = -static_cast<int32_t>(frame->word12);
            else
                top = static_cast<int32_t>(frame->word4);
            if (gob->gob_flags2 & (unsigned)0x400000)
                top = (gob->gob_yScale >> 8) * (top >> 8);
            upRight = gex::tile_attribute_table()[M1_GetBlockAttributeIDAtPos(gBlockAnims, gob->gob_xpos + 0x100000,
                                                                              gob->gob_ypos + top)]
                          .flags;
            right = gex::tile_attribute_table()[M1_GetBlockAttributeIDAtPos(gBlockAnims, gob->gob_xpos - 0x100000,
                                                                            gob->gob_ypos + top)]
                        .flags;
            upLeft = gex::tile_attribute_table()[M1_GetBlockAttributeIDAtPos(gBlockAnims, gob->gob_xpos + 0x100000,
                                                                             gob->gob_ypos)]
                         .flags;
            left = gex::tile_attribute_table()[M1_GetBlockAttributeIDAtPos(gBlockAnims, gob->gob_xpos - 0x100000,
                                                                           gob->gob_ypos)]
                       .flags;
            blockRight = gex::object_block_contour(gBlockAnims, gob->gob_xpos + 0x100000, gob->gob_ypos + top);
            blockLeft = gex::object_block_contour(gBlockAnims, gob->gob_xpos - 0x100000, gob->gob_ypos + top);
            px = (gob->gob_xpos + 0x100000) & 0x1fffff;
            if (blockRight & 0xfff) {
                contour =
                    M1_GetContourDataFromID(reinterpret_cast<const gex::LevelState *>(gBlockAnims), blockRight, px);
                if ((int)((gob->gob_ypos + top) & 0x1fffff) < contour)
                    upRight &= ~0x800000;
            }
            if (blockLeft & 0xfff) {
                contour =
                    M1_GetContourDataFromID(reinterpret_cast<const gex::LevelState *>(gBlockAnims), blockLeft, px);
                if ((int)((gob->gob_ypos + top) & 0x1fffff) < contour)
                    right &= ~0x800000;
            }
            if (!(upRight & 0x800000) && !(right & 0x800000) && ((upLeft & 0x800000) || (left & 0x800000)))
                gob->gob_flags = (gob->gob_flags & 0xe3ffffff) | 0x3000000;
            type = gex::tile_attribute_table()[M1_GetBlockAttributeIDAtPos(gBlockAnims, gob->gob_xpos,
                                                                           gob->gob_ypos + top)]
                       .flags;
            if ((type & 0x800000) && (type & 0xf000000) != 0x8000000 && (type & 0xf000000) != 0x4000000) {
                gob->gob_flags |= 0x1f000000;
                if (!(gob->gob_flags2 & 0x2000))
                    gob->gob_ypos = gob->gob_ypos - ((gob->gob_ypos + top) & 0x1fffff) + 0x220000;
            }
        } else if (dy > 0) {
            frame = GOB_GetCurrentFrameWithDefault(gob);
            isFlipped = gob->gob_flags & 0x40000000;
            if (isFlipped)
                top = -static_cast<int32_t>(frame->word12);
            else
                top = static_cast<int32_t>(frame->word4);
            if (isFlipped)
                bottom = -static_cast<int32_t>(frame->word4);
            else
                bottom = static_cast<int32_t>(frame->word12);
            blockRight = gex::tile_attribute_table()[M1_GetBlockAttributeIDAtPos(gBlockAnims, gob->gob_xpos + 0x100000,
                                                                                 gob->gob_ypos + bottom + 0x40000)]
                             .flags;
            upRight = gex::tile_attribute_table()[M1_GetBlockAttributeIDAtPos(gBlockAnims, gob->gob_xpos - 0x100000,
                                                                              gob->gob_ypos + bottom + 0x40000)]
                          .flags;
            right = gex::tile_attribute_table()[M1_GetBlockAttributeIDAtPos(gBlockAnims, gob->gob_xpos + 0x100000,
                                                                            gob->gob_ypos + top)]
                        .flags;
            upLeft = gex::tile_attribute_table()[M1_GetBlockAttributeIDAtPos(gBlockAnims, gob->gob_xpos - 0x100000,
                                                                             gob->gob_ypos + top)]
                         .flags;
            if (!(blockRight & 0x800000) && !(upRight & 0x800000) && ((right & 0x800000) || (upLeft & 0x800000)))
                gob->gob_flags = (gob->gob_flags & 0xe3ffffff) | 0x3000000;
        }
    }
    if (gob->gob_flags2 & 0x80) {
        gob->gob_xpos -= hotspotX;
        gob->gob_ypos -= hotspotY;
    }
}
}
