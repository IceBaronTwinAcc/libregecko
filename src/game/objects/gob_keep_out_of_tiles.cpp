#include "gex/game/collision_api.h"
#include "gex/game/object.h"
#include "gex/game/collision.h"
#include "gex/engine/debug.h"
extern "C" {
int collision_tile_attribute_is_solid(int, int);
void GOB_KeepRight(GXObject *, AngleEdges *);
void GOB_KeepLeft(GXObject *, AngleEdges *);
void collision_push_object_below_tile(GXObject *, AngleEdges *);
void collision_land_or_push_object_down(GXObject *, AngleEdges *);
extern char kStrObjectGobKeepGOBKeepOutOfTilesERROR[];

void GOB_KeepOutOfTiles(GXObject *gob) {
    AngleEdges edges;
    unsigned int tileHitMask;
    if (!CLD_ComputeAngleEdges(gob, &edges))
        return;
    tileHitMask = collision_tile_attribute_is_solid(edges.left, edges.top) ? 1 : 0;
    tileHitMask |= collision_tile_attribute_is_solid(edges.right, edges.top) ? 0x10 : 0;
    tileHitMask |= collision_tile_attribute_is_solid(edges.left, edges.bottom) ? 0x100 : 0;
    tileHitMask |= collision_tile_attribute_is_solid(edges.right, edges.bottom) ? 0x1000 : 0;
    switch (tileHitMask) {
    case 0x1:
    case 0x100:
    case 0x101:
        GOB_KeepRight(gob, &edges);
        break;
    case 0x10:
    case 0x1000:
    case 0x1010:
        GOB_KeepLeft(gob, &edges);
        break;
    case 0x11:
        collision_push_object_below_tile(gob, &edges);
        break;
    case 0x110:
    case 0x111:
        GOB_KeepRight(gob, &edges);
        collision_push_object_below_tile(gob, &edges);
        break;
    case 0x1001:
    case 0x1011:
        GOB_KeepLeft(gob, &edges);
        collision_push_object_below_tile(gob, &edges);
        break;
    case 0x1100:
        collision_land_or_push_object_down(gob, &edges);
        break;
    case 0x1101:
        GOB_KeepRight(gob, &edges);
        collision_land_or_push_object_down(gob, &edges);
        break;
    case 0x1110:
        GOB_KeepLeft(gob, &edges);
        collision_land_or_push_object_down(gob, &edges);
        break;
    case 0x1111:
        assert_fail(reinterpret_cast<const char *>(kStrObjectGobKeepGOBKeepOutOfTilesERROR));
        break;
    }
}
}
