#include "gex/game/object.h"
#include "gex/game/collision_api.h"
extern "C" {
void collision_handle_lethal_ceiling(void *object, void *block) {
    collision_kill_player_on_tile_touch(object);
    collision_resolve_ceiling_for_object(static_cast<GXObject *>(object));
}
}
