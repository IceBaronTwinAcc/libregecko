#include "gex/engine/globals.h"
#include "gex/engine/debug.h"
#include "gex/engine/render_api.h"
#include "gex/engine/archive_file.h"
#include "gex/engine/unaligned.h"
extern "C" {
extern volatile int gRezInitializationFrame;

void RezInit(void) {
    int i;
    int noiseValue;
    if (gRezInitializationFrame != gGameFrameCounter) {
        gRezInitializationFrame = gGameFrameCounter;
        unsigned char header[4];
        gex::write_archive_word(header, 0xffffff01);
        gRezNoisePalette.header = gex::load_native_u32(header);
        gRezNoisePalette.noise.cursor = 0;
        for (i = 1; i < 256; i++)
            gRezNoisePalette.noise.samples[i - 1] = noiseValue = (UTL_ReallyRandom32() & 1) ? 0 : 0x7fff;
    }
}
}
