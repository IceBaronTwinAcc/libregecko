#include "gex/engine/globals.h"
#include "gex/engine/fixed_arithmetic.h"
#include "gex/engine/spatial_sound.h"
#include "gex/game/object.h"

extern "C" {

void snd_play_sound_with_pan(int, int, int, int, int, int);
}

extern "C" void SND_PlayObSound(void *object, int32_t sound, int32_t volume, int32_t kind) {
    const auto *gob = static_cast<const GXObject *>(object);
    auto x = gex::wrap_subtract(gob->gob_xpos, gCameraXPosition);
    const auto y = gex::wrap_subtract(gob->gob_ypos, gCameraYPosition);
    if (x <= -0x600000 || x >= 0x1a00000 || y <= -0x400000 || y >= 0x1500000)
        return;
    x = gex::arithmetic_shift(gex::wrap_subtract(x, 0xa00000), 16);
    if (x <= -0xa0) {
        volume = gex::wrap_add(gex::wrap_add(x, 0xa0), volume);
        if (volume > 0x500)
            volume = 0x80;
    } else if (x >= 0xa0) {
        volume = gex::wrap_add(volume, gex::wrap_subtract(0xa0, x));
        if (volume < 0)
            volume = 0;
    }
    const int32_t pan = x <= -0x80 ? gex::wrap_add(x, 0x80) : x >= 0x80 ? gex::wrap_subtract(x, 0x80) : 0;
    if (volume)
        snd_play_sound_with_pan(sound, pan, 0, volume, kind, 0);
}
