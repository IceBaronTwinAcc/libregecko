#include "gex/game/globals.h"
#include "gex/game/object.h"
#include "gex/engine/level_api.h"
#include "gex/game/level_api.h"

extern "C" {
// VC4 orders commutative operands/registers by internal symbol numbering,

int TILES_CheckOneXPoint(void *, GXObject *, int (*)(GXObject *, unsigned char *), int);
int collision_record_motion_probe_hit(GXObject *, unsigned char *);

void collision_probe_solid_tile_at_position(GXObject *object, unsigned int tileX, unsigned int tileY) {
    gCollisionSolidTileFound = 0;
    unsigned int tileId = M1_GetBlockAttributeIDAtPos(gBlockAnims, tileX, tileY);
    if ((reinterpret_cast<const unsigned int *>(gTileAttributeTable)[tileId * 8] & 0x80000000) != 0) {
        int32_t savedX = object->gob_xpos;
        int32_t savedY = object->gob_ypos;
        int32_t savedDX = object->gob_xold;
        int32_t savedDY = object->gob_yold;
        object->gob_xpos = static_cast<int32_t>(tileX);
        object->gob_ypos = static_cast<int32_t>(tileY);
        object->gob_xold = static_cast<int32_t>(tileX - static_cast<uint32_t>(object->gob_xVel));
        object->gob_xold = static_cast<int32_t>(tileY - static_cast<uint32_t>(object->gob_yVel));
        gCollisionSolidTileFound = 0;
        TILES_CheckOneXPoint(gBlockAnims, object, collision_record_motion_probe_hit, 0);
        object->gob_xpos = savedX;
        object->gob_ypos = savedY;
        object->gob_xold = savedDX;
        object->gob_yold = savedDY;
    }
}
}
