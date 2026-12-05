#include "gex/game/object.h"
#include "gex/game/collision_api.h"
extern "C" {
int collision_resolve_ceiling_for_object(GXObject *gob) {
    gob->gob_ypos += 0x200000 - (gob->gob_extra180[2] & 0x1fffff);
    gob->gob_bottomEdge = (gob->gob_extra180[2] & 0xffe00000) + 0x200000;
    if (gob->gob_topEdge)
        collision_kill_player_if_colliding_object(0, gob);
    return 1;
}
}
