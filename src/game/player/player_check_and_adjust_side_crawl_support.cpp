#include "gex/game/collision_api.h"
#include "gex/engine/glob_runtime.h"
#include "gex/engine/level_api.h"
#include "gex/game/player_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object.h"
#include "gex/game/collision.h"
#include "gex/game/globals.h"
typedef struct ContourData {
    int unk0;
    int base;
    int last;
    unsigned char heights[1];
} ContourData;
typedef struct AngleProbe {
    int dx;
    int dy;
    int attr;
} AngleProbe;
extern "C" {

extern AngleProbe gPlayerSideCrawlSupportProbePoints[];
void player_follow_moving_platform(GXObject *);
int collision_get_wall_tile_flags(gex::LevelState *, int, int);
int TILES_CheckXTileClid(void *, GXObject *, int (*)(GXObject *, unsigned char *));
int TILES_CheckYTileClid(void *, GXObject *, int (*)(GXObject *, unsigned char *));
void player_apply_vertical_target_correction(GXObject *);
int player_check_and_adjust_side_crawl_support(GXObject *gob) {
    AngleEdges box;
    unsigned int orientationIndex;
    int wall;
    int flags;
    ContourData *data;
    int low;
    int high;
    int swap;
    flags = gob->gob_flags;
    if (platform_support_object) {
        orientationIndex = (flags & 0x80000000 ? 8 : 0) | gob->gob_angle >> 21;
        player_follow_moving_platform(gob);
        if (CLD_ComputeAngleEdges(static_cast<GXObject *>(platform_support_object), &box)) {
            GXObFrame *contour = reinterpret_cast<GXObFrame *>(box.frame);
            low = 0;
            high = 0;
            if (contour->flags & 2) {
                data = reinterpret_cast<ContourData *>(contour->hotspot_b);
                low = ((data->heights[0] - 1) << 16) + data->base;
                high = ((data->heights[data->last] - 1) << 16) + data->base;
                if (box.flipX) {
                    swap = low;
                    low = high;
                    high = swap;
                }
            }
            switch (orientationIndex) {
            case 0:
            case 12:
                if (box.top + high <= gob->gob_ypos - 0x180000 && gob->gob_ypos + 0x180000 <= box.bottom &&
                    gob->gob_xpos - 0x10000 <= box.right && box.right <= gob->gob_xpos + 0x10000)
                    return 1;
                break;
            case 2:
            case 14:
                if (box.left <= gob->gob_xpos - 0x180000 && gob->gob_xpos + 0x180000 <= box.right &&
                    gob->gob_ypos - 0x10000 <= box.bottom && box.bottom <= gob->gob_ypos + 0x10000)
                    return 1;
                break;
            case 4:
            case 8:
                if (box.top + low <= gob->gob_ypos - 0x180000 && gob->gob_ypos + 0x180000 <= box.bottom &&
                    gob->gob_xpos - 0x10000 <= box.left && box.left <= gob->gob_xpos + 0x10000)
                    return 1;
                break;
            }
        }
        return 0;
    }
    orientationIndex = (flags & 0x80000000 ? 8 : 0) | gob->gob_angle >> 21;
    wall = collision_get_wall_tile_flags(gBlockAnims, gob->gob_xpos, gob->gob_ypos);
    if (wall != ((AngleProbe *)((char *)gPlayerSideCrawlSupportProbePoints - 8))[orientationIndex].attr)
        return 0;
    wall = collision_get_wall_tile_flags(
        gBlockAnims,
        gob->gob_xpos + ((AngleProbe *)((char *)gPlayerSideCrawlSupportProbePoints - 8))[orientationIndex].dx,
        gob->gob_ypos + ((AngleProbe *)((char *)gPlayerSideCrawlSupportProbePoints - 8))[orientationIndex].dy);
    if (wall != ((AngleProbe *)((char *)gPlayerSideCrawlSupportProbePoints - 8))[orientationIndex].attr)
        return 0;
    wall = collision_get_wall_tile_flags(
        gBlockAnims,
        gob->gob_xpos - ((AngleProbe *)((char *)gPlayerSideCrawlSupportProbePoints - 8))[orientationIndex].dx,
        gob->gob_ypos - ((AngleProbe *)((char *)gPlayerSideCrawlSupportProbePoints - 8))[orientationIndex].dy);
    if (wall != ((AngleProbe *)((char *)gPlayerSideCrawlSupportProbePoints - 8))[orientationIndex].attr)
        return 0;
    wall = M1_GetBlockAttributeIDAtPos(gBlockAnims, gob->gob_xpos, gob->gob_ypos);
    switch (wall) {
    case 45:
        gob->gob_xpos -= 0x30000;
        TILES_CheckXTileClid(gBlockAnims, gob, 0);
        break;
    case 46:
        gob->gob_xpos += 0x30000;
        TILES_CheckXTileClid(gBlockAnims, gob, 0);
        break;
    case 78:
        gob->gob_ypos -= 0x30000;
        TILES_CheckYTileClid(gBlockAnims, gob, 0);
        break;
    case 79:
        gob->gob_ypos += 0x30000;
        TILES_CheckYTileClid(gBlockAnims, gob, 0);
        break;
    }
    switch (orientationIndex) {
    case 0:
    case 4:
    case 8:
    case 12:
        player_apply_vertical_target_correction(gob);
        TILES_CheckYTileClid(gBlockAnims, gob, 0);
        break;
    case 2:
    case 14:
        player_apply_horizontal_target_correction(gob);
        TILES_CheckXTileClid(gBlockAnims, gob, 0);
        break;
    }
    return 1;
}
}
