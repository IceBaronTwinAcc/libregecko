#include "gex/game/corner_offset.h"
#include "gex/game/object.h"
#include "gex/game/globals.h"

extern "C" {

extern unsigned int gPlayerOutsideCorner90ExitFacingByOrientation[];
extern unsigned int gPlayerOutsideCorner90SnapCornerByFacing[];

extern CornerRow gPlayerOutsideCorner90YMotionRows[];

int player_set_collision_edges_for_orientation(GXObject *gex);
void player_follow_moving_platform(GXObject *gex);
void player_snap_to_platform_corner(GXObject *gex, unsigned int corner);
void InitPlayerSideCrawl(GXObject *gex);
void PlayerSideOutside90Trans(GXObject *gex) {
    int direction;
    unsigned int nextDirection;
    if (player_set_collision_edges_for_orientation(gex)) {
        player_follow_moving_platform(gex);
        if ((gex->gob_work0 += 0x8000) > 0x10000) {
            direction = (gex->gob_flags & 0x80000000 ? 8 : 0) | gex->gob_angle >> 21;
            gex->gob_work0 -= 0x10000;
            gex->gob_currentFrameIndex++;
            gex->gob_xpos += gPlayerOutsideCorner90MotionOffsets[gPlayerOutsideCorner90XMotionRows[direction].ix]
                                                                [gex->gob_currentFrameIndex];
            gex->gob_ypos += gPlayerOutsideCorner90MotionOffsets[gPlayerOutsideCorner90YMotionRows[direction].ix]
                                                                [gex->gob_currentFrameIndex];
            if (gex->gob_currentFrameIndex > 3) {
                nextDirection = gPlayerOutsideCorner90ExitFacingByOrientation[direction];
                gex->gob_flags &= 0x7fffffff;
                gex->gob_angle = (nextDirection & 7) << 21;
                if (nextDirection & 8)
                    gex->gob_flags |= 0x80000000;
                if (platform_support_object)
                    player_snap_to_platform_corner(gex, gPlayerOutsideCorner90SnapCornerByFacing[nextDirection]);
                else {
                    gex->gob_xpos &= 0xffe00000;
                    gex->gob_ypos &= 0xffe00000;
                }
                gex->gob_xpos += gPlayerPlatformTurnStartOffsetXByFacing[nextDirection].dx;
                gex->gob_ypos += gPlayerPlatformTurnStartOffsetYByFacing[nextDirection].dx;
                InitPlayerSideCrawl(gex);
            }
        }
    }
}
}
