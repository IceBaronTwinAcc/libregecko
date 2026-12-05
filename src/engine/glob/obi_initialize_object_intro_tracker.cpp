#include "gex/game/object_intro.h"

extern "C" void OBI_InitializeObjectIntroTracker(ObjectIntroTracker *tracker, ObjectIntroCallback callback, int width,
                                                 int height, int unk0cValue, int unk10Value, int radius,
                                                 int removeRadius) {
    tracker->callback = callback;
    tracker->unk0c = unk0cValue;
    tracker->unk10 = unk10Value;
    tracker->xFirst = -1;
    tracker->xLast = -1;
    tracker->yFirst = -1;
    tracker->yLast = -1;
    tracker->prevX = -1;
    tracker->prevY = -1;
    tracker->width = width;
    tracker->height = height;
    tracker->radius = radius;
    tracker->remove_radius = removeRadius;
}
