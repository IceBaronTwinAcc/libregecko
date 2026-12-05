#include "gex/engine/debug.h"
#include "gex/game/gob.h"
extern "C" {
extern const char kStrPlayerSideInside90ErrorInitPlayerSideInside90Tran[];

void InitPlayerSideInside90Trans(void **gex) {
    GOB_ResetState(reinterpret_cast<GXObject *>(gex));
    assert_fail(kStrPlayerSideInside90ErrorInitPlayerSideInside90Tran);
}
}
