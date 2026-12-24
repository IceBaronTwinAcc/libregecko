#include "gex/game/level_state.h"
#include "gex/game/object.h"
#include "gex/game/collision_api.h"
#include "gex/game/level_api.h"
#include "gex/engine/block_requests.h"
extern "C" {

int collision_resolve_right_wall_for_object(GXObject *gob, unsigned short *block) {
    unsigned int id;
    unsigned int offset;
    int height;
    id = gex::archive_half(reinterpret_cast<const unsigned char *>(block) + 2);
    offset = gob->gob_extra180[1] & 0x1fffff;
    if (!(id & 0xfff)) {
        gob->gob_xpos -= offset + 1;
        gob->gob_leftEdge = (gob->gob_extra180[1] & 0xffe00000) - 1;
        if (gob->gob_rightEdge)
            collision_kill_player_if_colliding_object(0, gob);
        return 1;
    }
    height = M1_GetContourDataFromID(reinterpret_cast<const gex::LevelState *>(gBlockAnims), id, offset);
    if (height && (gob->gob_extra180[2] & 0x1fffff) >= height - 0x10000) {
        gob->gob_xpos -= offset + 1;
        gob->gob_leftEdge = (gob->gob_extra180[1] & 0xffe00000) - 1;
        if (gob->gob_rightEdge)
            collision_kill_player_if_colliding_object(0, gob);
        return 1;
    }
    return 0;
}
}
