#include "gex/game/collision_api.h"
extern "C" {
void collision_handle_damaging_right_wall(void *object, void *block) {
    collision_damage_player_on_tile_touch(reinterpret_cast<GXObject *>(object));
    collision_resolve_right_wall_for_object(reinterpret_cast<GXObject *>(object),
                                            reinterpret_cast<unsigned short *>(block));
}
}
