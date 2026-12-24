#include "../src/platform/dreamcast/audio_gain.h"

#include <cstdio>

int main() {
    using gex::dc::voice_volume;
    const bool ok = voice_volume(200, 50) == 100 && voice_volume(101, 50) == 51 && voice_volume(200, 50, -2000) == 10 &&
                    voice_volume(200, 0) == 0 && voice_volume(200, -1) == 0 && voice_volume(200, 101) == 200 &&
                    voice_volume(200, 100, -10000) == 0;
    if (!ok)
        std::fputs("Dreamcast master gain/attenuation regression\n", stderr);
    return ok ? 0 : 1;
}
