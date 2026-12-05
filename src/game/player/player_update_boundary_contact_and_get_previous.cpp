#include "gex/engine/level_api.h"
#include "gex/game/level_api.h"
#include "gex/game/globals.h"
#include "gex/game/object.h"
extern "C" {
// VC4 orders commutative operands/registers by internal symbol numbering,

extern int gPlayerBoundaryUpdateFrame;

extern GXObject *gPlayerBoundaryObject;
struct Level;
unsigned int player_update_boundary_contact_and_get_previous(GXObject *gob) {
    unsigned int tileAttribute;
    if (gGameFrameCounter != gPlayerBoundaryUpdateFrame || gPlayerBoundaryObject != gob) {
        gPlayerBoundaryObject = gob;
        gPlayerBoundaryUpdateFrame = gGameFrameCounter;
        tileAttribute = M1_GetBlockAttributeIDAtPos(gBlockAnims, gob->gob_xpos, gob->gob_ypos - 0x80000);
        if (tileAttribute >= 0x50 && tileAttribute <= 0x53)
            gob->gob_flags2 |= 0x100;
    }
    return (gob->gob_flags2 & 0x200) >> 9;
}
}
