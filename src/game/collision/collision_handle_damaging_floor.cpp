#include "gex/game/object.h"
#include "gex/game/collision_api.h"
extern "C" {
void collision_handle_damaging_floor(void *object, void *block) {
    collision_damage_player_on_tile_touch(reinterpret_cast<GXObject *>(object));
    collision_resolve_floor_for_object(reinterpret_cast<GXObject *>(object), reinterpret_cast<unsigned short *>(block));
}
}
