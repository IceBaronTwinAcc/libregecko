#include "gex/game/tile_attribute.h"
#include "gex/engine/glob_runtime.h"
#include "gex/game/level_state.h"
#include "gex/game/level_blocks.h"
#include "gex/game/object.h"
#include "gex/engine/level_api.h"
#include "gex/game/globals.h"

typedef struct HeightMap {
    int unk0;
    int base;
    int count;
    unsigned char heights[1];
} HeightMap;

extern "C" {

int32_t player_apply_tile_motion_effects_once_per_frame(GXObject *gob);
GXObFrame *GOB_GetCurrentFrameWithDefault(GXObject *gob);

void collision_move_object_x_along_tile_contours(GXObject *gob, int dx) {
    GXObFrame *frame;
    int top;
    int first;
    HeightMap *heightMap;
    unsigned int headBlock;
    unsigned int headFlags;
    int contour;
    unsigned int block;
    int glue;
    int last;
    unsigned int tileType;
    unsigned int px;
    int side;
    unsigned int wallFlags;
    unsigned int flip;
    gob->gob_xpos += dx;
    if (!gob->gob_oldContourDist && dx) {
        glue = GetGlueDist(gBlockAnims, gob);
        if (glue > -0x100000 && glue < 0x100000) {
            gob->gob_oldContourDist = 0;
            gob->gob_ypos += glue;
        } else {
            gob->gob_oldContourDist = glue;
            gob->gob_flags2 |= 0x1000;
        }
    }
    if (gob->gob_flags2 & 0x4000)
        player_apply_tile_motion_effects_once_per_frame(gob);
    if (!(gob->gob_flags & 0x10000))
        return;
    if (gob->gob_flags & 0x1f000000)
        return;
    if (!dx)
        return;
    flip = gob->gob_flags & 0x80000000;
    frame = GOB_GetCurrentFrameWithDefault(gob);
    if (frame->flags & 2) {
        heightMap = reinterpret_cast<HeightMap *>(frame->hotspot_b);
        first = flip ? heightMap->count - 1 : 0;
        last = flip ? 0 : heightMap->count - 1;
        if (dx < 0)
            last = first;
        top = ((heightMap->heights[last] - 1) << 16) + heightMap->base;
    } else if (gob->gob_flags & 0x40000000)
        top = -static_cast<int>(frame->word12);
    else
        top = static_cast<int>(frame->word4);
    if (dx >= 0)
        side = flip ? -static_cast<int>(frame->flags) : static_cast<int>(frame->word8);
    else
        side = flip ? -static_cast<int>(frame->word8) : static_cast<int>(frame->flags);
    if (gob->gob_flags2 & 0x400000) {
        top = (gob->gob_yScale >> 8) * (top >> 8);
        side = (gob->gob_xScale >> 8) * (side >> 8);
    }
    wallFlags =
        gex::tile_attribute_table()[M1_GetBlockAttributeIDAtPos(gBlockAnims, gob->gob_xpos + side, gob->gob_ypos + top)]
            .flags;
    headFlags = gex::tile_attribute_table()[M1_GetBlockAttributeIDAtPos(gBlockAnims, gob->gob_xpos + side,
                                                                        gob->gob_ypos - 0x10000)]
                    .flags;
    block = gex::object_block_contour(gBlockAnims, gob->gob_xpos + side, gob->gob_ypos + top);
    headBlock = gex::object_block_contour(gBlockAnims, gob->gob_xpos + side, gob->gob_ypos - 0x10000);
    px = (gob->gob_xpos + side) & 0x1fffff;
    if (block & 0xfff) {
        contour = M1_GetContourDataFromID(reinterpret_cast<const gex::LevelState *>(gBlockAnims), block, px);
        if ((int)((gob->gob_ypos + top) & 0x1fffff) < contour)
            wallFlags &= ~0x800000;
    }
    if (headBlock & 0xfff) {
        contour = M1_GetContourDataFromID(reinterpret_cast<const gex::LevelState *>(gBlockAnims), headBlock, px);
        if ((int)((gob->gob_ypos - 0x10000) & 0x1fffff) < contour)
            headFlags &= ~0x800000;
    }
    if ((headFlags | wallFlags) & 0x800000) {
        tileType =
            gex::tile_attribute_table()[M1_GetBlockAttributeIDAtPos(gBlockAnims, gob->gob_xpos, gob->gob_ypos)].flags &
            0xf000000;
        glue = GetGlueDist(gBlockAnims, gob);
        if (tileType == 0x4000000) {
            if (glue > 0)
                return;
            if (!(gob->gob_flags2 & 0x2000))
                gob->gob_ypos += glue;
            gob->gob_flags = (gob->gob_flags & 0xeaffffff) | 0xa000000;
            return;
        }
        if (tileType == 0x8000000) {
            if (glue > 0)
                return;
            if (!(gob->gob_flags2 & 0x2000))
                gob->gob_ypos += glue;
            gob->gob_flags = (gob->gob_flags & 0xe9ffffff) | 0x9000000;
            return;
        }
        headFlags &= 0xf000000;
        if ((headFlags != 0x8000000 && dx < 0) || (headFlags != 0x4000000 && dx >= 0)) {
            gob->gob_flags = (gob->gob_flags & 0xe0ffffff) | (dx < 0 ? 0x1000000 : 0x2000000);
            if (!(gob->gob_flags2 & 0x2000))
                gob->gob_xpos += (dx < 0 ? 0x200000 : 0) - ((gob->gob_xpos + side) & 0x1fffff);
        }
        return;
    }
    tileType = gex::tile_attribute_table()[M1_GetBlockAttributeIDAtPos(gBlockAnims, gob->gob_xpos + side,
                                                                       gob->gob_ypos + 0x100000)]
                   .flags &
               0xf000000;
    if (tileType == 0x4000000) {
        gob->gob_flags = (gob->gob_flags & 0xedffffff) | 0xd000000;
        return;
    }
    if (tileType == 0x8000000) {
        gob->gob_flags = (gob->gob_flags & 0xeeffffff) | 0xe000000;
        return;
    }
    block = gex::object_block_contour(gBlockAnims, gob->gob_xpos + side, gob->gob_ypos);
    if (block & 0xfff) {
        if (M1_GetContourDataFromID(reinterpret_cast<const gex::LevelState *>(gBlockAnims), block,
                                    (gob->gob_xpos + side) & 0x1fffff))
            return;
        tileType =
            gex::tile_attribute_table()[M1_GetBlockAttributeIDAtPos(gBlockAnims, gob->gob_xpos, gob->gob_ypos)].flags &
            0xf000000;
        if (tileType == 0x4000000 || tileType == 0x8000000)
            return;
        gob->gob_flags = (gob->gob_flags & 0xe4ffffff) | (dx < 0 ? 0x1000000 : 0x2000000) | 0x4000000;
    } else {
        tileType =
            gex::tile_attribute_table()[M1_GetBlockAttributeIDAtPos(gBlockAnims, gob->gob_xpos, gob->gob_ypos)].flags &
            0xf000000;
        if (tileType == 0x4000000 || tileType == 0x8000000)
            return;
        gob->gob_flags = (gob->gob_flags & 0xe4ffffff) | (dx < 0 ? 0x1000000 : 0x2000000) | 0x4000000;
    }
}
}
