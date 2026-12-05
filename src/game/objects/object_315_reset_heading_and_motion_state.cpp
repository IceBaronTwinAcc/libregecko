#include "gex/game/object.h"
#include "gex/game/globals.h"
#include "gex/game/object_api.h"

namespace {
GXObject *&object_315_head() {
    return *reinterpret_cast<GXObject **>(&::gObject315Head);
}
} // namespace

extern "C" {

void object_315_reset_heading_and_motion_state(void)

{
    object_315_head()->gob_angle = gObject315DiveReturnHeading << 0x10;
    gObject307DiveProgress = 0;
    gObject307SegmentMotionPhase = 0;
    gObject307DiveAcceleration = 0x8000;
    return;
}
}
