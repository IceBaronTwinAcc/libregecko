#include "gex/game/object_intro_data.h"

#include "gex/game/globals.h"

extern "C" void OBI_IntroduceAllImmediate(ObjectIntroTracker *tracker) {
    gex::validate_intro(*tracker);
    gScriptObiIntroduceAllImmediateStateFlag = 1;
    for (int32_t index = 0; index < tracker->count; ++index) {
        auto *entry = gex::intro_entry(*tracker, index);
        if (gex::archive_word(entry + 4) & 0x4000)
            tracker->callback(entry, tracker);
    }
    gScriptObiIntroduceAllImmediateStateFlag = 0;
}
