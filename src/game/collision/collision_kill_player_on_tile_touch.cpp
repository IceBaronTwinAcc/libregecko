#include "gex/game/object.h"
#include "gex/game/collision_api.h"
#include "gex/game/player_api.h"
extern "C" {
// Declaration order is load-bearing: VC4 orders the compare's operands by
int collision_kill_player_on_tile_touch(void *object) {
    void *collisionObject = object;
    void *playerObject = gPlayerObject;
    if (collisionObject == playerObject)
        collision_kill_player_if_colliding_object(0, static_cast<GXObject *>(collisionObject));
    return 0;
}
}
