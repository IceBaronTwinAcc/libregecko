#include "gex/engine/spatial_sound.h"
#include "gex/game/object.h"
#include "gex/game/level_api.h"

#include <cassert>

namespace {
int calls, last_sound, last_pan, last_volume, last_kind;
}
extern "C" {
volatile int gCameraXPosition, gCameraYPosition;
void snd_play_sound_with_pan(int sound, int pan, int unused, int volume, int kind, int rate) {
    assert(!unused && !rate);
    ++calls;
    last_sound = sound;
    last_pan = pan;
    last_volume = volume;
    last_kind = kind;
}
}

int main() {
    GXObject object{};
    object.gob_xpos = 0xa00000;
    SND_PlayObSound(&object, 7, 96, 64);
    assert(calls == 1 && last_sound == 7 && !last_pan && last_volume == 96 && last_kind == 64);
    object.gob_xpos = -0x500000;
    SND_PlayObSound(&object, 1, 96, 64);
    assert(calls == 2 && last_pan == -112 && last_volume == 16);
    object.gob_xpos = 0x1900000;
    SND_PlayObSound(&object, 2, 96, 64);
    assert(calls == 3 && last_pan == 112 && last_volume == 16);
    SND_PlayObSound(&object, 2, 1, 64);
    assert(calls == 3);
    object.gob_xpos = 0x1a00000;
    SND_PlayObSound(&object, 3, 96, 64);
    assert(calls == 3);
    gCameraXPosition = INT32_MIN;
    object.gob_xpos = INT32_MAX;
    SND_PlayObSound(&object, 9, 96, 64);
    assert(calls == 4 && last_sound == 9 && last_pan == -33 && last_volume == 95);
    return 0;
}
