#include "gex/game/input_record.h"
extern "C" {
void StartInputPlayback(int player, void *buffer, void **callbacks) {
    InputPlayback *playbackState;
    playbackState = &gInputRecords[player].playback;
    playbackState->cursor = static_cast<unsigned char *>(buffer);
    playbackState->callbacks = callbacks;
    playbackState->repeatCount = 0;
    playbackState->playing = 1;
}
}
