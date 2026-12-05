#include "gex/game/object.h"
#include "gex/game/collision_api.h"
extern "C" {
// VC4 orders commutative operands/registers by internal symbol numbering,

int collision_resolve_left_wall_for_object(GXObject *gob, unsigned short *block);
void collision_handle_damaging_left_wall(GXObject *gob, void *block) {
    collision_damage_player_on_tile_touch(reinterpret_cast<GXObject *>(gob));
    collision_resolve_left_wall_for_object(gob, reinterpret_cast<unsigned short *>(block));
}
}
