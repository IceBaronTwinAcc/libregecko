#include "gex/game/object.h"
#include "gex/game/level_state.h"

// --- get_glue_dist ---
// VC4 orders commutative operands/registers by internal symbol numbering,

static inline int AbsI(int x) {
    return x < 0 ? -x : x;
}

extern "C" unsigned int GetGlueDist(void *collisionData, GXObject *gob) {
    int nearestDistance;
    int contourDistance;
    int adjustedDistance;

    nearestDistance = collision_get_vertical_contour_distance(reinterpret_cast<const gex::LevelState *>(collisionData),
                                                              gob->gob_xpos, gob->gob_ypos);
    contourDistance =
        collision_get_vertical_contour_distance(reinterpret_cast<const gex::LevelState *>(collisionData), gob->gob_xpos,
                                                (unsigned int)((int)gob->gob_ypos - 0x200000));
    adjustedDistance = contourDistance - 0x200000;

    if (AbsI(adjustedDistance) < AbsI(nearestDistance)) {
        nearestDistance = adjustedDistance;
    }

    contourDistance =
        collision_get_vertical_contour_distance(reinterpret_cast<const gex::LevelState *>(collisionData), gob->gob_xpos,
                                                (unsigned int)((int)gob->gob_ypos + 0x200000));
    adjustedDistance = contourDistance + 0x200000;

    if (AbsI(adjustedDistance) >= AbsI(nearestDistance)) {
        adjustedDistance = nearestDistance;
    }

    return (unsigned int)adjustedDistance;
}
