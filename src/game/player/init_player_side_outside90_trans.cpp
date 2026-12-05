#include "gex/game/corner_offset.h"
#include "gex/game/gob.h"
#include "gex/game/object.h"
#include "gex/game/globals.h"

extern "C" {

extern unsigned int gPlayerOutsideCorner90PlatformSnapOffsets[];

void player_snap_to_platform_corner(GXObject *gex, unsigned int corner);
void PlayerSideOutside90Trans(GXObject *gex);
void InitPlayerSideOutside90Trans(GXObject *gex) {
    int direction;
    GOB_ResetState(reinterpret_cast<GXObject *>(gex));
    direction = (gex->gob_flags & 0x80000000 ? 8 : 0) | gex->gob_angle >> 21;
    gex->gob_state = 0x44;
    gex->gob_work0 = 0;
    gex->gob_currentFrameGroup = 0x52;
    gex->gob_currentFrameIndex = 0;
    if (platform_support_object)
        player_snap_to_platform_corner(gex, gPlayerOutsideCorner90PlatformSnapOffsets[direction]);
    else {
        gex->gob_xpos &= 0xffe00000;
        gex->gob_ypos &= 0xffe00000;
    }
    gex->gob_xpos += kPlayerCornerOffsetsByFacing[direction].dx;
    gex->gob_ypos += kPlayerCornerOffsetsByFacing[direction].dy;
    gex->gob_xpos += gPlayerOutsideCorner90MotionOffsets[gPlayerOutsideCorner90XMotionRows[direction].ix]
                                                        [gex->gob_currentFrameIndex];
    gex->gob_ypos += gPlayerOutsideCorner90MotionOffsets[gPlayerOutsideCorner90XMotionRows[direction].iy]
                                                        [gex->gob_currentFrameIndex];
    PlayerSideOutside90Trans(gex);
}
}
