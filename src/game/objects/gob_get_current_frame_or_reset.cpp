#include "gex/game/globals.h"
#include "gex/engine/debug.h"

typedef struct GXObFrame GXObFrame;

#include "gex/engine/glob_runtime.h"
#include "gex/game/object.h"
using GXLoadObject = Glob;

extern "C" {
GXObFrame *GOB_GetCurrentFrameOrReset(GXObject *gob) {
    GXObFrame *frame;
    GXLoadObject *lob;
    frame = 0;
    lob = static_cast<GXLoadObject *>(gob->load_data());
    if (lob && gob->gob_currentFrameIndex >= 0 && gob->gob_currentFrameGroup >= 0) {
        if (lob->gxlob_version) {
            if (gob->gob_currentFrameGroup >= lob->gxlob_numAnims) {
                assert_fail(reinterpret_cast<const char *>(kStrObjectRuntimeCurrentFrameGroupOutRangeObType),
                            gob->gob_type);
                return frame;
            }
            if (gob->gob_currentFrameIndex > lob->gxlob_numFrames[gob->gob_currentFrameGroup]) {
                assert_fail(reinterpret_cast<const char *>(kStrObjectRuntimeCurrentFrameIndexOutRangeObType),
                            gob->gob_type);
                return frame;
            }
        }
        frame = lob->gxlob_anims[gob->gob_currentFrameGroup][gob->gob_currentFrameIndex];
        if (!frame) {
            gob->gob_currentFrameIndex = 0;
            frame = lob->gxlob_anims[gob->gob_currentFrameGroup][0];
        }
    }
    return frame;
}
}
