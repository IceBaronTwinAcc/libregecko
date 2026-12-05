#include "gex/game/collision_api.h"
extern "C" {
extern "C" void collision_handle_damaging_nonsolid_tile(void **objectArg, void **) {
    void **object = objectArg;
    collision_damage_player_on_tile_touch(reinterpret_cast<GXObject *>(object));
    collision_no_solid_contact();
}
}
