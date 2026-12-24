#include "gex/game/level_state.h"
#include "gex/game/object.h"
#include "gex/game/collision_api.h"
#include "gex/game/level_api.h"
#include "gex/game/player_api.h"
#include "gex/engine/unaligned.h"
#include "gex/engine/block_requests.h"
extern "C" {

int collision_resolve_floor(GXObject *object, unsigned char *block) {
    unsigned int id;
    unsigned int xOffset;
    unsigned int yOffset;
    int height;

    if (object != gPlayerObject) {
        return collision_resolve_floor_for_object(object, reinterpret_cast<unsigned short *>(block));
    }
    id = gex::archive_half(block + 2);
    xOffset = (unsigned int)object->gob_extra180[1] & 0x1fffff;
    yOffset = (unsigned int)object->gob_extra180[2] & 0x1fffff;
    if ((id & 0xfff) == 0) {
        object->gob_ypos = object->gob_ypos - (yOffset + 1);
        object->gob_topEdge = (unsigned int)object->gob_extra180[2] & 0xffe00000;
        if (object->gob_bottomEdge != 0) {
            collision_kill_player_if_colliding_object(0, object);
        }
        return 1;
    }
    height = M1_GetContourDataFromID(reinterpret_cast<const gex::LevelState *>(gBlockAnims), id, xOffset);
    if ((height != 0) && (height + -0x10000 <= (int)yOffset)) {
        object->gob_ypos = object->gob_ypos + (height - (int)yOffset);
        object->gob_topEdge = ((unsigned int)object->gob_extra180[2] & 0xffe00000) + height;
        if (object->gob_bottomEdge != 0) {
            collision_kill_player_if_colliding_object(0, object);
        }
        return 1;
    }
    return 0;
}
}
