#include "gex/game/object.h"
#include "gex/game/collision.h"
extern "C" {
extern "C" int CLD_ComputeAngleEdges(GXObject *gob, AngleEdges *edges);

extern "C" void platform_separate_object_horizontally(GXObject *platform, GXObject *object) {
    AngleEdges platformEdges;
    AngleEdges objectEdges;
    int edgesValid;

    edgesValid = CLD_ComputeAngleEdges(platform, &platformEdges);
    if (edgesValid != 0) {
        edgesValid = CLD_ComputeAngleEdges(object, &objectEdges);
        if (edgesValid != 0) {
            if (object->gob_xpos < platform->gob_xpos) {
                object->gob_xpos = (platformEdges.left - objectEdges.right) + object->gob_xpos;
                return;
            }
            object->gob_xpos = (platformEdges.right - objectEdges.left) + object->gob_xpos;
        }
    }
}
}
