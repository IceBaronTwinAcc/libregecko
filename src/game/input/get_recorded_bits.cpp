#include "gex/game/input_api.h"
#include "gex/game/input_record.h"

// --- get_recorded_bits ---
extern "C" {
unsigned int GetRecordedBits(InputPlayback *playbackState) {
    PlayRecording(playbackState);
    return playbackState->buttons;
}
}
