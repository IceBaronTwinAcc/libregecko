#include "gex/game/globals.h"
#include "gex/engine/unaligned.h"
#include "gex/game/object.h"
#include "gex/engine/glob_runtime.h"
#include "gex/engine/native_lists.h"
#include <cstdint>
#include "gex/engine/quarter_sine.h"
#include "gex/game/collision.h"
#include "gex/game/collision_records.h"
#include <cstddef>
#include "gex/game/object_storage.h"
#include "gex/engine/debug.h"
#include "gex/game/collision_api.h"
#include "gex/game/object_api.h"

// --- cld_add_object_collision ---
extern "C" {
extern "C" {
extern const char kStrObjectRuntimeOutCollisionObjects[];
}
extern "C" {
extern const char kStrObjectRuntimeTryingAddCollisionRemovedObject[];
}

// VC4 orders commutative operands/registers by internal symbol numbering,

int CLD_CheckCollisionNormal(GXObject *gob, GXObject *with);
static void CLD_CheckCollisionNormalCallback(GXObject *gob, GXObject *with) {
    (void)CLD_CheckCollisionNormal(gob, with);
}

extern "C" void CLD_AddObjectCollision(GXObject *objectType, int *func1, int *func2, int *func3) {
    void *collisionNode;

    if ((objectType->gob_flags & 0x100000) != 0) {
        assert_fail(reinterpret_cast<const char *>(&kStrObjectRuntimeTryingAddCollisionRemovedObject),
                    objectType->gob_type);
        return;
    }
    if (func2 != (int *)0x0) {
        collisionNode = LST_RemTail((void **)&gFreeCollisionObjects);
        if (collisionNode == (void *)0x0) {
            TracePrintf_Debug((char *)&kStrObjectRuntimeOutCollisionObjects);
            return;
        }
        gCollisionQueryCount = gCollisionQueryCount + 1;
        gex::set_list_pointer(collisionNode, 2, objectType);
        objectType->gob_collidePriority = static_cast<int32_t>(reinterpret_cast<intptr_t>(func1));
        if (func3 == reinterpret_cast<int *>(CLD_CheckCollisionNormal))
            objectType->set_check_clid_fn(&CLD_CheckCollisionNormalCallback);
        else
            objectType->set_check_clid_fn(reinterpret_cast<void (*)(GXObject *, GXObject *)>(func3));
        objectType->set_collide_node(collisionNode);
        uint32_t mask = objectType->gob_flags & 0xfffff0ff;
        objectType->gob_flags = mask | (static_cast<uint32_t>(reinterpret_cast<uintptr_t>(func2)) << 8);
        LST_AddTail((void **)&gCollisionObjects, (void **)collisionNode);
    }
}
}

// --- cld_apply_angle_to_points ---
extern "C" {

#define ANG (angle >> 16)
#define COS_ANG (ANG + 64)
#define SINE_QUADRANT(a)                                                                                               \
    ((a) > 128 ? -(((a) - 128) > 64 ? gex::quarter_sine(256, -(a)) : gex::quarter_sine(-128, (a)))                     \
               : ((a) > 64 ? gex::quarter_sine(128, -(a)) : gex::quarter_sine(0, (a))))
void CLD_ApplyAngleToPoints(AnglePoints *points, int stepX, int stepY, int originX, int originY, int angle, int xScale,
                            int yScale) {
    int s;
    int c;
    int i;
    int *in;
    int *out;
    int x;
    int y;
    s = (ANG < 0 ? -(-ANG > 256 ? SINE_QUADRANT((-ANG) % 256) : SINE_QUADRANT(-ANG))
                 : (ANG > 256 ? SINE_QUADRANT(ANG % 256) : SINE_QUADRANT(ANG))) >>
        8;
    c = (COS_ANG < 0
             ? -(-COS_ANG > 256
                     ? SINE_QUADRANT((-COS_ANG) % 256)
                     : (-COS_ANG > 128
                            ? -((-COS_ANG - 128) > 64 ? gex::quarter_sine(320, ANG) : gex::quarter_sine(-192, -ANG))
                            : (-COS_ANG > 64 ? gex::quarter_sine(192, ANG) : gex::quarter_sine(-64, -ANG))))
             : (COS_ANG > 256
                    ? SINE_QUADRANT(COS_ANG % 256)
                    : (COS_ANG > 128
                           ? -((COS_ANG - 128) > 64 ? gex::quarter_sine(192, -ANG) : gex::quarter_sine(-64, ANG))
                           : (COS_ANG > 64 ? gex::quarter_sine(64, -ANG) : gex::quarter_sine(64, ANG))))) >>
        8;
    in = &points->x0;
    out = &points->rx0;
    for (i = 0; i < 4; i++) {
        x = (in[0] >> 8) * xScale >> 8;
        y = (in[1] >> 8) * yScale >> 8;
        out[0] = (x * c >> 8) - (y * s >> 8) + originX;
        out[1] = (y * c >> 8) + (x * s >> 8) + originY;
        in[0] += stepX;
        in[1] += stepY;
        in += 2;
        out += 2;
    }
}
}

// --- cld_call_all_collisions ---
extern "C" {
extern "C" void CLD_CallAllCollisions() {}
}

// --- cld_check_above_contour ---
typedef struct CollisionContour {
    int x;
    int y;
    int width;
    unsigned char heights[1];
} CollisionContour;
extern "C" int CLD_ComputeAngleEdges(GXObject *gob, AngleEdges *edges);
extern "C" int CLD_CheckAboveContour(GXObject *gob, CollisionEvent *hit) {
    AngleEdges b;
    AngleEdges a;
    GXObject *other;
    int rightEdgeX;
    int contourHeight;
    int leftEdgeX;
    int heightLimit;
    int leftEdgeB;
    int rightEdgeB;
    int i4;
    int leftHeightIndex;
    CollisionContour *contour;
    int i3;
    int contourStartX;
    int contourEndX;
    int rightHeightIndex;
    other = gob->hit_object();
    if (hit->type == 1) {
        CLD_ComputeAngleEdges(gob, &a);
        CLD_ComputeAngleEdges(other, &b);
    } else {
        a = hit->a;
        b = hit->b;
    }
    if (reinterpret_cast<GXObFrame *>(b.frame)->flags & 2) {
        contour = reinterpret_cast<CollisionContour *>(reinterpret_cast<GXObFrame *>(b.frame)->hotspot_b);
        if (gob->gob_flags & 0x80000000) {
            leftEdgeX = a.right;
            rightEdgeX = a.left;
        } else {
            leftEdgeX = a.left;
            rightEdgeX = a.right;
        }
        if (b.flipX) {
            leftEdgeB = b.right;
            rightEdgeB = b.left;
            contourStartX = b.x - (contour->width << 16) - contour->x;
            contourEndX = b.x - contour->x;
            i3 = contour->width;
            i4 = 0;
            leftHeightIndex = (leftEdgeX - contourEndX) >> 16;
            rightHeightIndex = (rightEdgeX - contourEndX) >> 16;
        } else {
            leftEdgeB = b.left;
            rightEdgeB = b.right;
            contourStartX = b.x + contour->x;
            contourEndX = (contour->width << 16) + contour->x + b.x;
            i4 = contour->width;
            leftHeightIndex = (leftEdgeX - contourStartX) >> 16;
            i3 = 0;
            rightHeightIndex = (rightEdgeX - contourStartX) >> 16;
        }
        heightLimit = a.bottom - contour->y - b.y;
        if (contourStartX < leftEdgeX && contourEndX > leftEdgeX) {
            contourHeight = contour->heights[leftHeightIndex] << 16;
            if (contourHeight > heightLimit)
                return 1;
        }
        if (contourStartX < rightEdgeX && contourEndX > rightEdgeX &&
            contour->heights[rightHeightIndex] << 16 > heightLimit)
            return 1;
        if ((leftEdgeB <= leftEdgeX && contourStartX > leftEdgeX) ||
            (leftEdgeB <= rightEdgeX && contourStartX > rightEdgeX)) {
            if (contour->heights[i3] << 16 > heightLimit)
                return 1;
        } else if ((contourEndX <= leftEdgeX && rightEdgeB > leftEdgeX) ||
                   (contourEndX <= leftEdgeX && rightEdgeB > leftEdgeX)) {
            if (contour->heights[i4] << 16 > heightLimit)
                return 1;
        }
    }
    return 0;
}

// --- cld_check_collision_funky_angle ---
typedef void (*HitCallback)(GXObject *, CollisionEvent *);
extern "C" void *memset(void *, int, size_t);
extern "C" {

int CLD_ComputeAnglePointsWithFrame(void *, int, int, int, AnglePoints *);
void CLD_ComputeAnglePointsWithHitArea(void *, int *, int, int, int, AnglePoints *);
int CLD_CheckRotatedRects(AnglePoints *, AnglePoints *);
}
[[maybe_unused]] static __inline int sineLookup(unsigned int u) {
    int v;
    if (u < 0x101) {
        if (u > 0x80) {
            if ((int)(u - 0x80) <= 0x40)
                v = gex::quarter_sine(-128, +u);
            else
                v = gex::quarter_sine(256, -u);
            v = -v;
        } else {
            if (u < 0x41)
                v = gex::quarter_sine(0, +u);
            else
                v = gex::quarter_sine(128, -u);
        }
    } else if (u < 0x81) {
        if (u < 0x41)
            v = gex::quarter_sine(0, +u);
        else
            v = gex::quarter_sine(128, -u);
    } else {
        if ((int)(u - 0x80) <= 0x40)
            v = gex::quarter_sine(-128, +u);
        else
            v = gex::quarter_sine(256, -u);
        v = -v;
    }
    return v;
}
[[maybe_unused]] static __inline int cosineLookup(unsigned int u) {
    unsigned int t = u + 0x40;
    int v;
    if (t < 0x101) {
        if (t > 0x80) {
            if ((int)(u - 0x40) < 0x41)
                v = gex::quarter_sine(-64, +u);
            else
                v = gex::quarter_sine(192, -u);
            v = -v;
        } else {
            if (t < 0x41)
                v = gex::quarter_sine(64, +u);
            else
                v = gex::quarter_sine(64, -u);
        }
    } else {
        t &= 0xff;
        if (t < 0x81) {
            if (t < 0x41)
                v = gex::quarter_sine(0, +t);
            else
                v = gex::quarter_sine(128, -t);
        } else {
            if ((int)(t - 0x80) < 0x41)
                v = gex::quarter_sine(-128, +t);
            else
                v = gex::quarter_sine(256, -t);
            v = -v;
        }
    }
    return v;
}
[[maybe_unused]] static __inline void worldPosition(GXObject *o, int *x, int *y) {
    GXObject *p = o->parent();
    int ox = o->gob_xpos, otherY = o->gob_ypos;
    if (p == 0) {
        *x = ox;
        *y = otherY;
    } else {
        GXObject *next = p->parent();
        int sx = 0, sy = 0;
        while (next != 0) {
            sx += p->gob_xpos;
            sy += p->gob_ypos;
            p = next;
            next = p->parent();
        }
        *x = ox + p->gob_xpos + sx;
        *y = p->gob_ypos + sy + otherY;
    }
}
static __inline void setHit(GXObject *gob, GXObject *b, int *aa, int *bb) {
    gob->set_hit_object(b);
    gob->set_hit_box(reinterpret_cast<int32_t *>(aa));
    gob->set_hit_other_box(reinterpret_cast<int32_t *>(bb));
    b->set_hit_object(gob);
    b->set_hit_box(reinterpret_cast<int32_t *>(bb));
    b->set_hit_other_box(reinterpret_cast<int32_t *>(aa));
}
[[maybe_unused]] static __inline void sendHits(GXObject *gob, GXObject *b, int c) {
    CollisionEvent event = {};
    event.code = c;
    event.type = 1;
    if (gob->clid_fn<HitCallback>())
        gob->clid_fn<HitCallback>()(gob, &event);
    if (b->clid_fn<HitCallback>())
        b->clid_fn<HitCallback>()(b, &event);
}
extern "C" int CLD_CheckCollisionFunkyAngle(GXObject *gob, GXObject *otherObject) {
    int ax, ay, bx, by, dx, dy, cosine, sine, localAx, localAy, localBx, localBy;
    volatile int otherY;
    AnglePoints pointsA, pointsB;
    int *hitBoxesA;
    CollisionEvent collisionEvent;
    GXObject *parentA = gob->parent();
    int counter = *(volatile int *)&gCollisionProcessState;
    GXObject *parentB = otherObject->parent();
    *(volatile int *)&gCollisionProcessState = counter + 1;
    ax = gob->gob_xpos;
    if (parentA) {
        int ox = ax, sx = 0;
        by = gob->gob_ypos;
        volatile int sy = 0;
        while (parentA->parent()) {
            sx += parentA->gob_xpos;
            sy += parentA->gob_ypos;
            parentA = parentA->parent();
        }
        ax = ox + (parentA->gob_xpos + sx);
        ay = by + (parentA->gob_ypos + sy);
    } else {
        ay = gob->gob_ypos;
    }
    bx = otherObject->gob_xpos;
    if (parentB) {
        GXObject *next = parentB->parent();
        otherY = otherObject->gob_ypos;
        int sx = 0, sy = 0;
        while (next) {
            sx += parentB->gob_xpos;
            sy += parentB->gob_ypos;
            parentB = next;
            next = parentB->parent();
        }
        bx = (parentB->gob_xpos + bx) + sx;
        by = (parentB->gob_ypos + otherY) + sy;
    } else {
        by = otherObject->gob_ypos;
    }
    dx = (ax - bx) >> 8;
    dy = (ay - by) >> 8;
    {
        int phase = ((unsigned int)(-otherObject->gob_angle) & 0xff0000) >> 16;
        cosine =
            ((phase + 64) < 0
                 ? -((-(phase + 64)) > 256
                         ? (((-(phase + 64)) % 256) > 128
                                ? -((((-(phase + 64)) % 256) - 128) > 64
                                        ? gex::quarter_sine(256, (128 - (((-(phase + 64)) % 256) - 128)) - 256)
                                        : gex::quarter_sine(-128, (((-(phase + 64)) % 256) - 128) + 128))
                                : ((((-(phase + 64)) % 256)) > 64
                                       ? gex::quarter_sine(128, (128 - (((-(phase + 64)) % 256))) - 128)
                                       : gex::quarter_sine(0, (((-(phase + 64)) % 256)))))
                         : ((-(phase + 64)) > 128
                                ? -(((-(phase + 64)) - 128) > 64
                                        ? gex::quarter_sine(320, (128 - ((-(phase + 64)) - 128)) - 320)
                                        : gex::quarter_sine(-192, ((-(phase + 64)) - 128) + 192))
                                : ((-(phase + 64)) > 64 ? gex::quarter_sine(192, (128 - (-(phase + 64))) - 192)
                                                        : gex::quarter_sine(-64, (-(phase + 64)) + 64))))
                 : ((phase + 64) > 256
                        ? (((phase + 64) % 256) > 128
                               ? -((((phase + 64) % 256) - 128) > 64
                                       ? gex::quarter_sine(256, (128 - (((phase + 64) % 256) - 128)) - 256)
                                       : gex::quarter_sine(-128, (((phase + 64) % 256) - 128) + 128))
                               : ((((phase + 64) % 256)) > 64
                                      ? gex::quarter_sine(128, (128 - (((phase + 64) % 256))) - 128)
                                      : gex::quarter_sine(0, (((phase + 64) % 256)))))
                        : ((phase + 64) > 128 ? -(((phase + 64) - 128) > 64
                                                      ? gex::quarter_sine(192, (128 - ((phase + 64) - 128)) - 192)
                                                      : gex::quarter_sine(-64, ((phase + 64) - 128) + 64))
                                              : ((phase + 64) > 64 ? gex::quarter_sine(64, (128 - (phase + 64)) - 64)
                                                                   : gex::quarter_sine(64, (phase + 64) - 64))))) >>
            8;
        sine = (phase < 0
                    ? -((-phase) > 256
                            ? (((-phase) % 256) > 128
                                   ? -((((-phase) % 256) - 128) > 64
                                           ? gex::quarter_sine(256, (128 - (((-phase) % 256) - 128)) - 256)
                                           : gex::quarter_sine(-128, (((-phase) % 256) - 128) + 128))
                                   : ((((-phase) % 256)) > 64 ? gex::quarter_sine(128, (128 - (((-phase) % 256))) - 128)
                                                              : gex::quarter_sine(0, (((-phase) % 256)))))
                            : ((-phase) > 128
                                   ? -(((-phase) - 128) > 64 ? gex::quarter_sine(256, (128 - ((-phase) - 128)) - 256)
                                                             : gex::quarter_sine(-128, ((-phase) - 128) + 128))
                                   : ((-phase) > 64 ? gex::quarter_sine(128, (128 - (-phase)) - 128)
                                                    : gex::quarter_sine(0, (-phase)))))
                    : (phase > 256
                           ? ((phase % 256) > 128
                                  ? -(((phase % 256) - 128) > 64
                                          ? gex::quarter_sine(256, (128 - ((phase % 256) - 128)) - 256)
                                          : gex::quarter_sine(-128, ((phase % 256) - 128) + 128))
                                  : (((phase % 256)) > 64 ? gex::quarter_sine(128, (128 - ((phase % 256))) - 128)
                                                          : gex::quarter_sine(0, ((phase % 256)))))
                           : (phase > 128 ? -((phase - 128) > 64 ? gex::quarter_sine(256, (128 - (phase - 128)) - 256)
                                                                 : gex::quarter_sine(-128, (phase - 128) + 128))
                                          : (phase > 64 ? gex::quarter_sine(128, (128 - phase) - 128)
                                                        : gex::quarter_sine(0, (phase)))))) >>
               8;
    }
    localAx = bx + cosine * dx - sine * dy;
    localAy = by + sine * dx + cosine * dy;
    {
        int phase = ((unsigned int)(-gob->gob_angle) & 0xff0000) >> 16;
        cosine =
            ((phase + 64) < 0
                 ? -((-(phase + 64)) > 256
                         ? (((-(phase + 64)) % 256) > 128
                                ? -((((-(phase + 64)) % 256) - 128) > 64
                                        ? gex::quarter_sine(256, (128 - (((-(phase + 64)) % 256) - 128)) - 256)
                                        : gex::quarter_sine(-128, (((-(phase + 64)) % 256) - 128) + 128))
                                : ((((-(phase + 64)) % 256)) > 64
                                       ? gex::quarter_sine(128, (128 - (((-(phase + 64)) % 256))) - 128)
                                       : gex::quarter_sine(0, (((-(phase + 64)) % 256)))))
                         : ((-(phase + 64)) > 128
                                ? -(((-(phase + 64)) - 128) > 64
                                        ? gex::quarter_sine(320, (128 - ((-(phase + 64)) - 128)) - 320)
                                        : gex::quarter_sine(-192, ((-(phase + 64)) - 128) + 192))
                                : ((-(phase + 64)) > 64 ? gex::quarter_sine(192, (128 - (-(phase + 64))) - 192)
                                                        : gex::quarter_sine(-64, (-(phase + 64)) + 64))))
                 : ((phase + 64) > 256
                        ? (((phase + 64) % 256) > 128
                               ? -((((phase + 64) % 256) - 128) > 64
                                       ? gex::quarter_sine(256, (128 - (((phase + 64) % 256) - 128)) - 256)
                                       : gex::quarter_sine(-128, (((phase + 64) % 256) - 128) + 128))
                               : ((((phase + 64) % 256)) > 64
                                      ? gex::quarter_sine(128, (128 - (((phase + 64) % 256))) - 128)
                                      : gex::quarter_sine(0, (((phase + 64) % 256)))))
                        : ((phase + 64) > 128 ? -(((phase + 64) - 128) > 64
                                                      ? gex::quarter_sine(192, (128 - ((phase + 64) - 128)) - 192)
                                                      : gex::quarter_sine(-64, ((phase + 64) - 128) + 64))
                                              : ((phase + 64) > 64 ? gex::quarter_sine(64, (128 - (phase + 64)) - 64)
                                                                   : gex::quarter_sine(64, (phase + 64) - 64))))) >>
            8;
        sine = (phase < 0
                    ? -((-phase) > 256
                            ? (((-phase) % 256) > 128
                                   ? -((((-phase) % 256) - 128) > 64
                                           ? gex::quarter_sine(256, (128 - (((-phase) % 256) - 128)) - 256)
                                           : gex::quarter_sine(-128, (((-phase) % 256) - 128) + 128))
                                   : ((((-phase) % 256)) > 64 ? gex::quarter_sine(128, (128 - (((-phase) % 256))) - 128)
                                                              : gex::quarter_sine(0, (((-phase) % 256)))))
                            : ((-phase) > 128
                                   ? -(((-phase) - 128) > 64 ? gex::quarter_sine(256, (128 - ((-phase) - 128)) - 256)
                                                             : gex::quarter_sine(-128, ((-phase) - 128) + 128))
                                   : ((-phase) > 64 ? gex::quarter_sine(128, (128 - (-phase)) - 128)
                                                    : gex::quarter_sine(0, (-phase)))))
                    : (phase > 256
                           ? ((phase % 256) > 128
                                  ? -(((phase % 256) - 128) > 64
                                          ? gex::quarter_sine(256, (128 - ((phase % 256) - 128)) - 256)
                                          : gex::quarter_sine(-128, ((phase % 256) - 128) + 128))
                                  : (((phase % 256)) > 64 ? gex::quarter_sine(128, (128 - ((phase % 256))) - 128)
                                                          : gex::quarter_sine(0, ((phase % 256)))))
                           : (phase > 128 ? -((phase - 128) > 64 ? gex::quarter_sine(256, (128 - (phase - 128)) - 256)
                                                                 : gex::quarter_sine(-128, (phase - 128) + 128))
                                          : (phase > 64 ? gex::quarter_sine(128, (128 - phase) - 128)
                                                        : gex::quarter_sine(0, (phase)))))) >>
               8;
    }
    localBx = ax + (sine * dy - cosine * dx);
    localBy = ay - sine * dx - cosine * dy;
    if (!CLD_ComputeAnglePointsWithFrame(gob, localAx, localAy, (gob->gob_angle - otherObject->gob_angle) & 0xff0000,
                                         &pointsA))
        return 0;
    if (!CLD_ComputeAnglePointsWithFrame(otherObject, localBx, localBy,
                                         (otherObject->gob_angle - gob->gob_angle) & 0xff0000, &pointsB))
        return 0;
    if (!CLD_CheckRotatedRects(&pointsA, &pointsB))
        return 0;
    ++gCollisionCandidatePairCount;
    hitBoxesA = reinterpret_cast<int *>(static_cast<CFrame *>(pointsA.frame)->boxes);
    if (hitBoxesA && reinterpret_cast<int *>(static_cast<CFrame *>(pointsB.frame)->boxes)) {
        int *hitBoxA, *hitBoxB;
        for (hitBoxA = hitBoxesA; hitBoxA[0] != (int)0x80000000; hitBoxA += 4) {
            hitBoxB = reinterpret_cast<int *>(static_cast<CFrame *>(pointsB.frame)->boxes);
            CLD_ComputeAnglePointsWithHitArea(gob, hitBoxA, localAx, localAy,
                                              (gob->gob_angle - otherObject->gob_angle) & 0xff0000, &pointsA);
            for (; hitBoxB[0] != (int)0x80000000; hitBoxB += 4) {
                CLD_ComputeAnglePointsWithHitArea(otherObject, hitBoxB, localBx, localBy,
                                                  (otherObject->gob_angle - gob->gob_angle) & 0xff0000, &pointsB);
                if (CLD_CheckRotatedRects(&pointsA, &pointsB)) {
                    setHit(gob, otherObject, hitBoxA, hitBoxB);
                    memset(&collisionEvent, 0, sizeof(collisionEvent));
                    if (gob->clid_fn<HitCallback>()) {
                        collisionEvent.code = 1;
                        collisionEvent.type = 1;
                        gob->clid_fn<HitCallback>()(gob, &collisionEvent);
                    }
                    if (otherObject->clid_fn<HitCallback>()) {
                        CollisionEvent other;
                        other.a = collisionEvent.b;
                        other.b = collisionEvent.a;
                        other.code = 1;
                        other.type = 1;
                        otherObject->clid_fn<HitCallback>()(otherObject, &other);
                    }
                    return 1;
                }
            }
        }
    }
    setHit(gob, otherObject, 0, 0);
    if (gob->clid_fn<HitCallback>()) {
        collisionEvent.code = 0;
        collisionEvent.type = 1;
        gob->clid_fn<HitCallback>()(gob, &collisionEvent);
    }
    if (otherObject->clid_fn<HitCallback>()) {
        CollisionEvent other;
        other.a = collisionEvent.b;
        other.b = collisionEvent.a;
        other.code = 0;
        other.type = 1;
        otherObject->clid_fn<HitCallback>()(otherObject, &other);
    }
    return 1;
}

// --- cld_check_rotated_rects ---
extern "C" int CLD_CheckRotatedRects(AnglePoints *rectA, AnglePoints *rectB) {
    int p2x0 = rectB->x0;
    int p2y0 = rectB->y0;
    int p2x1 = rectB->x2;
    int p2y1 = rectB->y2;

    for (int i1 = 0; i1 < 4; ++i1) {
        int x = (&rectA->rx0)[i1 * 2];
        int y = (&rectA->rx0)[i1 * 2 + 1];
        if (x >= p2x0 && x <= p2x1 && y >= p2y0 && y <= p2y1)
            return 1;
    }

    int p1x0 = rectA->x0;
    int p1y0 = rectA->y0;
    int p1x1 = rectA->x2;
    int p1y1 = rectA->y2;
    for (int i2 = 0; i2 < 4; ++i2) {
        int x = (&rectB->rx0)[i2 * 2];
        int y = (&rectB->rx0)[i2 * 2 + 1];
        if (x >= p1x0 && x <= p1x1 && y >= p1y0 && y <= p1y1)
            return 1;
    }
    return 0;
}

// --- cld_collide_with_rest ---
typedef void (*CheckClidFunc)(GXObject *gob, GXObject *with);
extern "C" {
extern unsigned int gObjectCollisionShapeByType[12];
void CLD_CollideWithRest(int collisionPriority, CollideObject *collisionObject) {
    GXObject *other;
    GXObject *gob;
    CollideObject *otherCollisionObject;
    CheckClidFunc check;
    unsigned int priorityMask;
    gob = static_cast<GXObject *>(gex::list_pointer(collisionObject, 2));
    priorityMask = 1 << collisionPriority;
    otherCollisionObject = static_cast<CollideObject *>(gex::list_pointer(collisionObject, 0));
    while (collisionPriority <= 11) {
        if (gObjectCollisionShapeByType[collisionPriority] & priorityMask) {
            while (gex::list_pointer(otherCollisionObject, 0)) {
                other = static_cast<GXObject *>(gex::list_pointer(otherCollisionObject, 2));
                otherCollisionObject = static_cast<CollideObject *>(gex::list_pointer(otherCollisionObject, 0));
                if (other && gob != other) {
                    check = other->check_clid_fn<CheckClidFunc>();
                    if (check != CLD_CheckCollisionNormalCallback) {
                        if (check)
                            check(other, gob);
                    } else {
                        check = gob->check_clid_fn<CheckClidFunc>();
                        if (check)
                            check(gob, other);
                    }
                }
            }
        }
        if (++collisionPriority <= 11)
            otherCollisionObject =
                static_cast<CollideObject *>(gex::list_pointer(&gCollisionObjectsByType[collisionPriority], 0));
    }
}
}

// --- cld_compute_angle_edges ---
extern "C" int CLD_ComputeAngleEdgesWithFrame(AngleEdges *);
extern "C" int CLD_ComputeAngleEdges(GXObject *gob, AngleEdges *edges) {
    GXObject *child = gob->parent();
    GXObFrame *frame = GOB_GetCurrentFrameWithDefault(gob);
    edges->frame = reinterpret_cast<int *>(frame);
    if (frame == 0)
        return 0;
    if (static_cast<int32_t>(frame->word8) < static_cast<int32_t>(frame->flags))
        return 0; // frame layout: {left, top, right, bottom}
    if (child != 0) {
        volatile int savedX = gob->gob_xpos;
        volatile int savedY = gob->gob_ypos;
        int sumX = 0;
        int sumY = 0;
        GXObject *cur = child;
        if (cur->parent() != 0) {
            do {
                sumX += cur->gob_xpos;
                sumY += cur->gob_ypos;
                cur = cur->parent();
            } while (cur->parent() != 0);
        }
        edges->x = cur->gob_xpos + sumX + savedX;
        edges->y = cur->gob_ypos + sumY + savedY;
    } else {
        edges->x = gob->gob_xpos;
        edges->y = gob->gob_ypos;
    }
    edges->flipX = (int)(static_cast<uint32_t>(gob->gob_flags) >> 0x1f);
    edges->flipY = (int)((gob->gob_flags & 0x40000000) >> 0x1e);
    edges->angle = (static_cast<unsigned int>(gob->gob_angle) + 0x1000U) & 0xc00000U;
    return CLD_ComputeAngleEdgesWithFrame(edges);
}

// --- cld_compute_angle_edges_with_frame ---
// source layout: {left, top, right, bottom}
extern "C" int CLD_ComputeAngleEdgesWithFrame(AngleEdges *frame) {
    if (frame->frame != 0) {
        unsigned int quadrant;
        int *source;
        quadrant = (frame->angle + 0x200000U) & 0xC00000U;
        source = frame->frame;
        frame->angle = quadrant;
        if (frame->flipX) {
            frame->left = -source[2];
            frame->right = -source[0];
        } else {
            frame->left = source[0];
            frame->right = source[2];
        }
        if (frame->flipY) {
            frame->top = -source[3];
            frame->bottom = -source[1];
        } else {
            frame->top = source[1];
            frame->bottom = source[3];
        }
        if (quadrant != 0) {
            if (quadrant == 0x400000U) {
                int temp = frame->top;
                frame->top = frame->left;
                frame->left = -frame->bottom;
                frame->bottom = frame->right;
                frame->right = -temp;
            } else if (quadrant == 0x800000U) {
                int t1 = frame->top;
                int t2 = frame->bottom;
                frame->top = -t2;
                frame->bottom = -t1;
                t1 = frame->left;
                t2 = frame->right;
                frame->left = -t2;
                frame->right = -t1;
            } else if (quadrant == 0xC00000U) {
                int temp = frame->top;
                frame->top = -frame->right;
                frame->right = frame->bottom;
                frame->bottom = -frame->left;
                frame->left = temp;
            }
        }
        frame->right += frame->x;
        frame->left += frame->x;
        frame->top += frame->y;
        frame->bottom += frame->y;
        return 1;
    }
    return 0;
}

// --- cld_remove_all_cld_objs_from_all_lists ---
extern "C" {
void CLD_FreeAllRemovedCldObjectsFromList(ObjectList *, int);
void cld_free_removed_objects_from_all_lists(void) {
    int list = 0;
    auto *listHead = gCollisionObjectsByType;
    do {
        CLD_FreeAllRemovedCldObjectsFromList(listHead, list);
        ++listHead;
        ++list;
    } while (listHead < gCollisionObjectsByType + 12);
    CLD_FreeAllRemovedCldObjectsFromList(&gCollisionObjects, -1);
}
}

// --- cld_remove_all_collision_objects ---
extern "C" {
void CLD_RemoveAllCollisionObjects() {
    for (auto &list : gCollisionObjectsByType)
        cld_move_list_objects_to_free_pool(reinterpret_cast<void **>(&list));
    cld_move_list_objects_to_free_pool(reinterpret_cast<void **>(&gCollisionObjects));
}
}

// --- cld_remove_object_collision ---
extern "C" void CLD_RemoveObjectCollision(GXObject *object) {
    void *collisionNode = object->collide_node<void>();
    if (collisionNode != nullptr) {
        gex::set_list_pointer(collisionNode, 2, nullptr);
        object->set_collide_node(nullptr);
    }
}

// --- cld_reset_collides ---
extern "C" {
extern "C" void CLD_ResetCollides() {}
}

// --- cld_set_object_collision_type ---
extern "C" {
extern "C" void CLD_AddObjectCollision(GXObject *, int *, int *, int *);
extern "C" void CLD_SetObjectCollisionType(GXObject *object, int collisionType) {
    CLD_RemoveObjectCollision(object);
    CLD_AddObjectCollision(object, reinterpret_cast<int *>(static_cast<intptr_t>(object->gob_collidePriority)),
                           reinterpret_cast<int *>(collisionType),
                           reinterpret_cast<int *>(object->check_clid_fn<void (*)(GXObject *, GXObject *)>()));
}
}
