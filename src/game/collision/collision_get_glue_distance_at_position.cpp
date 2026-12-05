#include "gex/game/object.h"
#include "gex/game/object.h"
#include "gex/game/collision_api.h"
extern "C" {
// VC4 orders commutative operands/registers by internal symbol numbering,

int collision_get_glue_distance_at_position(void *level, GXObject *gob, int x, int y) {
    int result;
    int xpos = gob->gob_xpos;
    int ypos = gob->gob_ypos;
    gob->gob_xpos = x;
    gob->gob_ypos = y;
    result = GetGlueDist(level, gob);
    gob->gob_xpos = xpos;
    gob->gob_ypos = ypos;
    return result;
}
}
