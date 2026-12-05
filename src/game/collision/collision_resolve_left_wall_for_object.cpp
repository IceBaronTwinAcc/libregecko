#include "gex/game/level_state.h"
#include "gex/game/object.h"
#include "gex/game/collision_api.h"
#include "gex/game/level_api.h"
extern "C" {

int collision_resolve_left_wall_for_object(GXObject *gob, unsigned short *block) {
    unsigned int id;
    unsigned int offset;
    int height;
    id = block[1];
    offset = gob->gob_extra180[1] & 0x1fffff;
    if (!(id & 0xfff)) {
        gob->gob_xpos += 0x200000 - offset;
        gob->gob_rightEdge = (gob->gob_extra180[1] & 0xffe00000) + 0x200000;
        if (gob->gob_leftEdge)
            collision_kill_player_if_colliding_object(0, gob);
        return 1;
    }
    height = M1_GetContourDataFromID(reinterpret_cast<const gex::LevelState *>(gBlockAnims), id, offset);
    if (height && (gob->gob_extra180[2] & 0x1fffff) >= height - 0x10000) {
        gob->gob_xpos += 0x200000 - offset;
        gob->gob_rightEdge = (gob->gob_extra180[1] & 0xffe00000) + 0x200000;
        if (gob->gob_leftEdge)
            collision_kill_player_if_colliding_object(0, gob);
        return 1;
    }
    return 0;
}
}