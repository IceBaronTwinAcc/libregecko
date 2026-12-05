#include "gex/game/pair.h"
#include "gex/game/object.h"
#include "gex/game/globals.h"

extern "C" {
extern unsigned int gPlayerOutsideCorner45ExitFacingByOrientation[];

extern Pair gPlayerOutsideCorner45XMotionRowByFacing[];

extern int gPlayerOutsideCorner45MotionOffsets[][5];
int player_set_collision_edges_for_orientation(GXObject *gex);
void InitPlayerSideCrawl(GXObject *gex);
void PlayerSideOutside45Trans(GXObject *gex) {
    unsigned int dir, flags;
    if (player_set_collision_edges_for_orientation(gex)) {
        if ((gex->gob_work0 += 0x8000) > 0x10000) {
            flags = gex->gob_flags;
            dir = (flags & 0x80000000 ? 8 : 0) | gex->gob_angle >> 21;
            gex->gob_work0 -= 0x10000;
            gex->gob_currentFrameIndex++;
            gex->gob_xpos += gPlayerOutsideCorner45MotionOffsets[gPlayerOutsideCorner45XMotionRowByFacing[dir].a]
                                                                [gex->gob_currentFrameIndex];
            gex->gob_ypos += gPlayerOutsideCorner45MotionOffsets[gPlayerOutsideCorner45YMotionRowByFacing[dir].a]
                                                                [gex->gob_currentFrameIndex];
            if (gex->gob_currentFrameIndex > 3) {
                dir = gPlayerOutsideCorner45ExitFacingByOrientation[dir];
                flags &= 0x7fffffff;
                gex->gob_flags = flags;
                gex->gob_angle = (dir & 7) << 21;
                if (dir & 8) {
                    flags |= 0x80000000;
                    gex->gob_flags = flags;
                }
                gex->gob_xpos &= 0xffe00000;
                gex->gob_xpos |= gPlayerPlatformTurnStartOffsetXByFacing[dir].dx;
                gex->gob_ypos &= 0xffe00000;
                gex->gob_ypos |= gPlayerPlatformTurnStartOffsetYByFacing[dir].dx;
                InitPlayerSideCrawl(gex);
            }
        }
    }
}
}
