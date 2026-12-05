#include "gex/game/globals.h"
#include "gex/game/level_state.h"
#include "gex/game/object.h"
#include "gex/game/collision_api.h"
#include "gex/game/level_api.h"
#include "gex/game/player_api.h"
extern "C" {

int collision_resolve_right_wall(GXObject *gob, unsigned short *block) {
    unsigned int id;
    int offset;
    int height;
    if (gob != gPlayerObject)
        return collision_resolve_right_wall_for_object(gob, block);
    id = block[1];
    offset = gob->gob_extra180[1] & 0x1fffff;
    if (!(id & 0xfff)) {
        gPlayerTileCollisionContactCount++;
        if (gPlayerTileCollisionSurfaceHeight < 0)
            gPlayerTileCollisionSurfaceHeight = gob->gob_extra180[2] & 0xffe00000;
        gob->gob_xpos -= offset;
        gob->gob_leftEdge = gob->gob_extra180[1] & 0xffe00000;
        if (gob->gob_rightEdge)
            collision_kill_player_if_colliding_object(0, gob);
        return 1;
    }
    height = M1_GetContourDataFromID(reinterpret_cast<const gex::LevelState *>(gBlockAnims), id, offset);
    if (height && (gob->gob_extra180[2] & 0x1fffff) >= height - 0x10000) {
        gPlayerTileCollisionContactCount++;
        if (gPlayerTileCollisionSurfaceHeight < 0)
            gPlayerTileCollisionSurfaceHeight = (gob->gob_extra180[2] & 0xffe00000) + height - 0x10000;
        gob->gob_xpos -= offset;
        gob->gob_leftEdge = gob->gob_extra180[1] & 0xffe00000;
        if (gob->gob_rightEdge)
            collision_kill_player_if_colliding_object(0, gob);
        return 1;
    }
    return 0;
}
}
