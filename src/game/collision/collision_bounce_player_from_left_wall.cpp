#include "gex/game/globals.h"
#include "gex/game/object.h"
#include "gex/game/gob.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"
extern "C" {

void object_finish_tile_animation_immediately(GXObject *);
int collision_resolve_left_wall(GXObject *, void *);
int collision_bounce_player_from_left_wall(GXObject *gob, void *arg) {
    GXObject *spawnedObject;
    if (gPlayerObject == gob) {
        if (gTileAnimationObjects[0])
            object_finish_tile_animation_immediately(reinterpret_cast<GXObject *>(gTileAnimationObjects[0]));
        spawnedObject = GOB_AddObject(0x11c, gob->gob_extra180[1], gob->gob_ypos, 0);
        if (spawnedObject) {
            gTileAnimationObjects[0] = spawnedObject;
            spawnedObject->gob_work3 = 0;
        }
        collision_resolve_left_wall(gob, arg);
        gob->gob_xVel = gPlayerWallKnockbackParameters[gPlayerBounceVelocityIndex][0];
        gob->gob_yVel = gPlayerWallKnockbackParameters[gPlayerBounceVelocityIndex][1];
        gPlayerWallBounceVelocity = gPlayerWallKnockbackParameters[gPlayerBounceVelocityIndex++][2];
        if (gPlayerBounceVelocityIndex == 4)
            gPlayerBounceVelocityIndex--;
        return 0;
    }
    return collision_resolve_left_wall(gob, arg);
}
}
