#include "gex/game/tile_attribute.h"
#include "gex/game/object.h"
#include "gex/game/collision_api.h"
#include "gex/game/globals.h"
#include "gex/game/tile_attributes.h"
#include "gex/engine/block_requests.h"
extern "C" {
// VC4 orders commutative operands/registers by internal symbol numbering,

int collision_resolve_diagonal_ceiling(GXObject *gob, unsigned short *block) {
    int xoffset;
    int checkYPosition;
    int yoffset;
    int maxYOffset;
    xoffset = gob->gob_extra180[1] & 0x1fffff;
    checkYPosition = gob->gob_extra180[2];
    yoffset = checkYPosition & 0x1fffff;
    const auto type = gex::archive_half(reinterpret_cast<const unsigned char *>(block) + 6);
    switch (gex_tile_attributes[type].flags & 0xf000000) {
    case 0x1000000:
        if (yoffset <= xoffset) {
            gob->gob_ypos += xoffset - yoffset;
            gob->gob_bottomEdge = (checkYPosition & 0xffe00000) + xoffset;
            if (gob->gob_topEdge)
                collision_kill_player_if_colliding_object(0, gob);
            return 1;
        }
        break;
    case 0x2000000:
        maxYOffset = 0x1f0000 - xoffset;
        if (yoffset <= maxYOffset) {
            gob->gob_ypos += maxYOffset - yoffset;
            gob->gob_bottomEdge = (checkYPosition & 0xffe00000) + maxYOffset;
            if (gob->gob_topEdge)
                collision_kill_player_if_colliding_object(0, gob);
            return 1;
        }
        break;
    case 0x4000000:
        return collision_resolve_ceiling_for_object(gob);
    case 0x8000000:
        return collision_resolve_ceiling_for_object(gob);
    }
    return 0;
}
}
