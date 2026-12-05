#include "gex/game/collision_api.h"
#include "gex/game/player_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object.h"
#include "gex/game/collision.h"
#include "gex/game/globals.h"
extern "C" unsigned char gPlayerSideGetupVerticalOffsetsByFrame;
typedef struct GexTileStruct GexTileStruct;
extern "C" {

int player_set_collision_edges_for_orientation(GXObject *gex);
int collision_get_platform_contour_endpoints(GXObject *platform, AngleEdges *edge, int *left, int *right);
void PlayerSideGetup(GXObject *gex) {
    int left;
    int right;
    AngleEdges edge;
    int frame;
    GXObject *platform;
    if (player_set_collision_edges_for_orientation(gex) && ++gex->gob_work0 >= 2) {
        frame = ++gex->gob_currentFrameIndex;
        gex->gob_work0 = 0;
        if (gex->gob_flags & 0x80000000)
            gex->gob_xpos += gPlayerSideGetupOffsetX[frame];
        else
            gex->gob_xpos -= gPlayerSideGetupOffsetX[frame];
        gex->gob_ypos += ((int *)((char *)&gPlayerSideGetupVerticalOffsetsByFrame))[frame];
        if (frame > 3) {
            if (platform_support_object) {
                collision_get_platform_contour_endpoints(static_cast<GXObject *>(platform_support_object), &edge, &left,
                                                         &right);
                platform = static_cast<GXObject *>(platform_support_object);
                gex->gob_f114 = 0;
                gex->gob_topEdge = 1;
                gex->set_rider(platform);
                platform_support_object = 0;
            }
            draw_character(gBlockAnims, reinterpret_cast<GXObject *>(gex));
            InitPlayerStand(reinterpret_cast<GXObject *>(gex));
        }
    }
}
}
