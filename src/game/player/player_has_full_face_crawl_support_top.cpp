#include "gex/game/player_api.h"
#include "gex/game/object.h"
#include "gex/game/globals.h"

extern "C" int player_has_full_face_crawl_support_top(GXObject *playerObject) {
    int sampleLimit;
    int sampleIndex;

    player_collect_face_crawl_support_samples(playerObject);
    sampleLimit = ((((unsigned int)playerObject->gob_angle + 0x200000U) & 0x400000U) == 0) ? 3 : 4;
    sampleIndex = 0;
    if (0 < sampleLimit) {
        do {
            if (gPlayerPlayerAirborneFaceCrawlTableSlot4[sampleIndex] == 0) {
                return 0;
            }
            sampleIndex = sampleIndex + 1;
        } while (sampleIndex < sampleLimit);
    }
    return 1;
}
