#include "gex/game/object.h"
#include "gex/engine/glob_runtime.h"

extern "C" {
extern const int gTrigTable[];
GXObFrame *GOB_GetCurrentFrameWithDefault(GXObject *gob);
int GOB_GetHotSpot(GXObject *gob, int hotspotSet, int hotspotIndex, int *outX, int *outY) {
    GXObFrame *frame;
    GlobFrameLinks *hotspots;
    int *hotspotData;
    int cosine;
    int x;
    int y;
    int sine;

    frame = GOB_GetCurrentFrameWithDefault(gob);
    if (!frame)
        return 0;
    hotspots = frame->frames;
    if (hotspots && hotspots->last >= hotspotSet &&
        (hotspotData = reinterpret_cast<int *>(hotspots->frames[hotspotSet])) != 0 &&
        hotspotData[0] > hotspotIndex) {
        hotspotIndex = hotspotIndex * 2 + 1;
        x = hotspotData[hotspotIndex];
        y = hotspotData[hotspotIndex + 1];
        if (gob->gob_flags & 0x80000000)
            x = -x;
        if (gob->gob_flags & 0x40000000)
            y = -y;
        if (gob->gob_xScale != 0x10000)
            x = (x >> 16) * gob->gob_xScale;
        if (gob->gob_yScale != 0x10000)
            y = (y >> 16) * gob->gob_yScale;
        if (gob->gob_angle) {
            sine = ((gob->gob_angle >> 16) < 0
                        ? -((-(gob->gob_angle >> 16)) > 256
                                ? (((-(gob->gob_angle >> 16)) % 256) > 128
                                       ? -((((-(gob->gob_angle >> 16)) % 256) - 128) > 64
                                               ? gTrigTable[128 - (((-(gob->gob_angle >> 16)) % 256) - 128)]
                                               : gTrigTable[((-(gob->gob_angle >> 16)) % 256) - 128])
                                       : ((((-(gob->gob_angle >> 16)) % 256)) > 64
                                              ? gTrigTable[128 - (((-(gob->gob_angle >> 16)) % 256))]
                                              : gTrigTable[((-(gob->gob_angle >> 16)) % 256)]))
                                : ((-(gob->gob_angle >> 16)) > 128
                                       ? -(((-(gob->gob_angle >> 16)) - 128) > 64
                                               ? gTrigTable[128 - ((-(gob->gob_angle >> 16)) - 128)]
                                               : gTrigTable[(-(gob->gob_angle >> 16)) - 128])
                                       : ((-(gob->gob_angle >> 16)) > 64 ? gTrigTable[128 - (-(gob->gob_angle >> 16))]
                                                                         : gTrigTable[-(gob->gob_angle >> 16)])))
                        : ((gob->gob_angle >> 16) > 256
                               ? (((gob->gob_angle >> 16) % 256) > 128
                                      ? -((((gob->gob_angle >> 16) % 256) - 128) > 64
                                              ? gTrigTable[128 - (((gob->gob_angle >> 16) % 256) - 128)]
                                              : gTrigTable[((gob->gob_angle >> 16) % 256) - 128])
                                      : ((((gob->gob_angle >> 16) % 256)) > 64
                                             ? gTrigTable[128 - (((gob->gob_angle >> 16) % 256))]
                                             : gTrigTable[((gob->gob_angle >> 16) % 256)]))
                               : ((gob->gob_angle >> 16) > 128
                                      ? -(((gob->gob_angle >> 16) - 128) > 64
                                              ? gTrigTable[128 - ((gob->gob_angle >> 16) - 128)]
                                              : gTrigTable[(gob->gob_angle >> 16) - 128])
                                      : ((gob->gob_angle >> 16) > 64 ? gTrigTable[128 - (gob->gob_angle >> 16)]
                                                                     : gTrigTable[gob->gob_angle >> 16]))));
            cosine = (((gob->gob_angle >> 16) + 64) < 0
                          ? -((-((gob->gob_angle >> 16) + 64)) > 256
                                  ? (((-((gob->gob_angle >> 16) + 64)) % 256) > 128
                                         ? -((((-((gob->gob_angle >> 16) + 64)) % 256) - 128) > 64
                                                 ? gTrigTable[128 - (((-((gob->gob_angle >> 16) + 64)) % 256) - 128)]
                                                 : gTrigTable[((-((gob->gob_angle >> 16) + 64)) % 256) - 128])
                                         : ((((-((gob->gob_angle >> 16) + 64)) % 256)) > 64
                                                ? gTrigTable[128 - (((-((gob->gob_angle >> 16) + 64)) % 256))]
                                                : gTrigTable[((-((gob->gob_angle >> 16) + 64)) % 256)]))
                                  : ((-((gob->gob_angle >> 16) + 64)) > 128
                                         ? -(((-((gob->gob_angle >> 16) + 64)) - 128) > 64
                                                 ? gTrigTable[128 - ((-((gob->gob_angle >> 16) + 64)) - 128)]
                                                 : gTrigTable[(-((gob->gob_angle >> 16) + 64)) - 128])
                                         : ((-((gob->gob_angle >> 16) + 64)) > 64
                                                ? gTrigTable[128 - (-((gob->gob_angle >> 16) + 64))]
                                                : gTrigTable[-((gob->gob_angle >> 16) + 64)])))
                          : (((gob->gob_angle >> 16) + 64) > 256
                                 ? ((((gob->gob_angle >> 16) + 64) % 256) > 128
                                        ? -(((((gob->gob_angle >> 16) + 64) % 256) - 128) > 64
                                                ? gTrigTable[128 - ((((gob->gob_angle >> 16) + 64) % 256) - 128)]
                                                : gTrigTable[(((gob->gob_angle >> 16) + 64) % 256) - 128])
                                        : (((((gob->gob_angle >> 16) + 64) % 256)) > 64
                                               ? gTrigTable[128 - ((((gob->gob_angle >> 16) + 64) % 256))]
                                               : gTrigTable[(((gob->gob_angle >> 16) + 64) % 256)]))
                                 : (((gob->gob_angle >> 16) + 64) > 128
                                        ? -((((gob->gob_angle >> 16) + 64) - 128) > 64
                                                ? gTrigTable[128 - (((gob->gob_angle >> 16) + 64) - 128)]
                                                : gTrigTable[((gob->gob_angle >> 16) + 64) - 128])
                                        : (((gob->gob_angle >> 16) + 64) > 64
                                               ? gTrigTable[128 - ((gob->gob_angle >> 16) + 64)]
                                               : gTrigTable[(gob->gob_angle >> 16) + 64]))));
            x >>= 16;
            y >>= 16;
            *outX = x * cosine - y * sine;
            *outY = x * sine + y * cosine;
            return 1;
        }
        *outX = x;
        *outY = y;
        return 1;
    }
    return 0;
}
}
