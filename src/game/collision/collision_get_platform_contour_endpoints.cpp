#include "gex/game/collision_api.h"
#include "gex/engine/glob_runtime.h"
#include "gex/game/object.h"
#include "gex/game/collision.h"
#include "gex/game/globals.h"
typedef struct PlatformContour {
    int unk0;
    int baseY;                /* 0x4 */
    int count;                /* 0x8 */
    unsigned char heights[4]; /* 0xc */
} PlatformContour;
extern "C" {
// VC4 orders commutative operands/registers by internal symbol numbering,
int collision_get_platform_contour_endpoints(void *unused, AngleEdges *edge, int *left, int *right) {
    (void)unused;
    PlatformContour *contour;
    GXObFrame *tile;
    int index;
    int height;
    if (platform_support_object) {
        if (CLD_ComputeAngleEdges(static_cast<GXObject *>(platform_support_object), edge)) {
            tile = reinterpret_cast<GXObFrame *>(edge->frame);
            *left = edge->top;
            *right = edge->top;
            if (tile->flags & 2) {
                contour = reinterpret_cast<PlatformContour *>(tile->hotspot_b);
                index = edge->flipX ? contour->count - 1 : 0;
                height = contour->heights[index];
                if (height)
                    *left = (contour->baseY + (height - 1) * 0x10000) + edge->y;
                index = !edge->flipX ? contour->count - 1 : 0;
                height = contour->heights[index];
                if (height)
                    *right = (contour->baseY + (height - 1) * 0x10000) + edge->y;
            }
            return 1;
        }
    }
    return 0;
}
}
