#include "gex/game/object_api.h"
#include "gex/game/object_intro.h"
extern "C" void OIN_SetIntroDistance(unsigned int introDistance) {
    for (int i = 0; i < gObjectIntroTrackerCount; ++i) {
        if (M1_ObjectIntroTrackerTable[i] != nullptr)
            M1_ObjectIntroTrackerTable[i]->radius = static_cast<int32_t>(introDistance);
    }
}
