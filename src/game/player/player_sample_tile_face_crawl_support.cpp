#include "gex/game/globals.h"
#include "gex/game/level_api.h"
#include "gex/game/level_state.h"
#include "gex/game/object.h"
#include "gex/game/level_blocks.h"
typedef struct TileInfo {
    unsigned int flags;
    int unk4[7];
} TileInfo;
extern "C" {

void player_sample_tile_face_crawl_support(GXObject *gob) {
    int left, right, top, bottom, x, y, i;
    const unsigned char *tile;
    unsigned int solid;
    int mask, mask2, contour, id;
    unsigned int solid2;
    if ((gob->gob_angle + 0x200000) & 0x100000 << 2) {
        left = gob->gob_xpos - 0x180000;
        right = gob->gob_xpos + 0x180000;
        top = gob->gob_ypos - 0x100000;
        bottom = gob->gob_ypos + 0x100000;
    } else {
        left = gob->gob_xpos - 0x100000;
        right = gob->gob_xpos + 0x100000;
        top = gob->gob_ypos - 0x180000;
        bottom = gob->gob_ypos + 0x180000;
    }
    top += gPlayerStateTileOffsets[gob->gob_state] - 0x200000;
    bottom += gPlayerStateTileOffsets[gob->gob_state] - 0x200000;
    i = 0;
    x = left;
    for (;;) {
        if (x >= 0 && x < gex::map_width(*gBlockAnims)) {
            if (top >= 0 && top < gex::map_height(*gBlockAnims)) {
                tile = check_wall_collision_inner(gBlockAnims, x, top);
                if (tile && (id = gex::archive_half(tile + 6)) <= 0x7d) {
                    solid = (gex::tile_attribute_table()[id].flags & 0xf0000) >> 16;
                    mask = 1 << (((x & 0x100000) == 0) | ((top & 0x100000) ? 0 : 2));
                    if (gex::archive_half(tile + 2)) {
                        contour = M1_GetContourDataFromID(reinterpret_cast<const gex::LevelState *>(gBlockAnims),
                                                          gex::archive_half(tile + 2), x);
                        if (contour && (top & 0x1f0000) >= contour - 0x10000)
                            solid = 0;
                    }
                    if (solid & mask)
                        gPlayerPlayerAirborneFaceCrawlTableSlot4[i] = 1;
                }
            }
            if (bottom >= 0 && bottom < gex::map_height(*gBlockAnims)) {
                tile = check_wall_collision_inner(gBlockAnims, x, bottom);
                if (tile && (id = gex::archive_half(tile + 6)) <= 0x7d) {
                    solid = (gex::tile_attribute_table()[id].flags & 0xf0000) >> 16;
                    mask = 1 << (((x & 0x100000) == 0) | ((bottom & 0x100000) ? 0 : 2));
                    if (gex::archive_half(tile + 2)) {
                        contour = M1_GetContourDataFromID(reinterpret_cast<const gex::LevelState *>(gBlockAnims),
                                                          gex::archive_half(tile + 2), x);
                        if (contour && (bottom & 0x1f0000) >= contour - 0x10000)
                            solid = 0;
                    }
                    if (solid & mask)
                        gPlayerPlayerAirborneFaceCrawlTable[i] = 1;
                }
            }
        }
        if (x == right)
            break;
        i++;
        x += 0x100000;
        if (x > right)
            x = right;
    }
    i = 0;
    y = top;
    for (;;) {
        if (y >= 0 && y < gex::map_height(*gBlockAnims)) {
            if (left >= 0 && left < gex::map_width(*gBlockAnims)) {
                tile = check_wall_collision_inner(gBlockAnims, left, y);
                if (tile && (id = gex::archive_half(tile + 6)) <= 0x7d) {
                    solid = (gex::tile_attribute_table()[id].flags & 0xf0000) >> 16;
                    mask = 1 << (((left & 0x100000) == 0) | ((y & 0x100000) ? 0 : 2));
                    if (gex::archive_half(tile + 2)) {
                        contour = M1_GetContourDataFromID(reinterpret_cast<const gex::LevelState *>(gBlockAnims),
                                                          gex::archive_half(tile + 2), left);
                        if (contour && (y & 0x1f0000) >= contour - 0x10000)
                            solid = 0;
                    }
                    if (solid & mask)
                        gPlayerPlayerAirborneFaceCrawlTableSlot2[i] = 1;
                }
            }
            if (right >= 0 && right < gex::map_width(*gBlockAnims)) {
                tile = check_wall_collision_inner(gBlockAnims, right, y);
                if (tile && (id = gex::archive_half(tile + 6)) <= 0x7d) {
                    solid2 = (gex::tile_attribute_table()[id].flags & 0xf0000) >> 16;
                    mask2 = 1 << (((right & 0x100000) == 0) | ((y & 0x100000) ? 0 : 2));
                    if (gex::archive_half(tile + 2)) {
                        contour = M1_GetContourDataFromID(reinterpret_cast<const gex::LevelState *>(gBlockAnims),
                                                          gex::archive_half(tile + 2), right);
                        if (contour && (y & 0x1f0000) >= contour - 0x10000)
                            solid2 = 0;
                    }
                    if (solid2 & mask2)
                        gPlayerPlayerAirborneFaceCrawlTableSlot3[i] = 1;
                }
            }
        }
        if (y == bottom)
            break;
        i += 1;
        y += 0x100000;
        if (y > bottom)
            y = bottom;
    }
}
}
