#include "gex/game/collision_api.h"
#include "gex/game/globals.h"
#include "gex/game/collision_records.h"
#include "gex/game/object.h"
typedef void (*ClidCallback)(GXObject *, void *);

#include "gex/game/collision.h"
static inline HitBox *frameBoxes(const int *frame) {
    return reinterpret_cast<const CFrame *>(frame)->boxes;
}
extern "C" {
int CLD_CheckCollisionAngle(GXObject *gob, GXObject *other);
int CLD_CheckCollisionFunkyAngle(GXObject *gob, GXObject *other);
int CLD_CheckCollisionNormal(GXObject *gob, GXObject *other) {
    CollisionEvent collisionRecord;
    HitBox *hitBoxA;
    HitBox *hitBoxB;
    int leftA;
    int rightA;
    int topA;
    int bottomA;
    int leftB;
    int rightB;
    int topB;
    int bottomB;
    if ((gob->gob_angle & 0x3f0000) || (other->gob_angle & 0x3f0000) || gob->gob_xScale != 0x10000 ||
        gob->gob_yScale != 0x10000 || other->gob_xScale != 0x10000 || other->gob_yScale != 0x10000)
        return CLD_CheckCollisionFunkyAngle(gob, other);
    if (((gob->gob_angle + 0x200000) & 0xc00000) || ((other->gob_angle + 0x200000) & 0xc00000))
        return CLD_CheckCollisionAngle(gob, other);
    gCollisionNormalCheckState++;
    if (!CLD_ComputeAngleEdges(gob, &collisionRecord.a))
        return 0;
    if (!CLD_ComputeAngleEdges(other, &collisionRecord.b))
        return 0;
    if (collisionRecord.a.right < collisionRecord.b.left || collisionRecord.a.bottom < collisionRecord.b.top ||
        collisionRecord.a.left > collisionRecord.b.right || collisionRecord.a.top > collisionRecord.b.bottom)
        return 0;
    gCollisionCandidatePairCount++;
    hitBoxA = frameBoxes(collisionRecord.a.frame);
    if (hitBoxA) {
        hitBoxB = frameBoxes(collisionRecord.b.frame);
        if (hitBoxB) {
            while (hitBoxA->left != (int)0x80000000) {
                hitBoxB = frameBoxes(collisionRecord.b.frame);
                if (collisionRecord.a.flipX) {
                    leftA = -hitBoxA->right;
                    rightA = -hitBoxA->left;
                } else {
                    leftA = hitBoxA->left;
                    rightA = hitBoxA->right;
                }
                if (collisionRecord.a.flipY) {
                    topA = -hitBoxA->bottom;
                    bottomA = -hitBoxA->top;
                } else {
                    topA = hitBoxA->top;
                    bottomA = hitBoxA->bottom;
                }
                for (; hitBoxB->left != (int)0x80000000; hitBoxB++) {
                    if (collisionRecord.b.flipX) {
                        leftB = -hitBoxB->right;
                        rightB = -hitBoxB->left;
                    } else {
                        leftB = hitBoxB->left;
                        rightB = hitBoxB->right;
                    }
                    if (collisionRecord.b.flipY) {
                        topB = -hitBoxB->bottom;
                        bottomB = -hitBoxB->top;
                    } else {
                        topB = hitBoxB->top;
                        bottomB = hitBoxB->bottom;
                    }
                    if (collisionRecord.b.x + leftB <= collisionRecord.a.x + rightA &&
                        collisionRecord.a.y + bottomA >= collisionRecord.b.y + topB &&
                        collisionRecord.a.x + leftA <= collisionRecord.b.x + rightB &&
                        collisionRecord.a.y + topA <= collisionRecord.b.y + bottomB) {
                        gob->set_hit_object(other);
                        gob->set_hit_box(reinterpret_cast<int32_t *>(hitBoxA));
                        gob->set_hit_other_box(reinterpret_cast<int32_t *>(hitBoxB));
                        other->set_hit_object(gob);
                        other->set_hit_box(reinterpret_cast<int32_t *>(hitBoxB));
                        other->set_hit_other_box(reinterpret_cast<int32_t *>(hitBoxA));
                        if (gob->clid_fn<ClidCallback>()) {
                            collisionRecord.code = 1;
                            collisionRecord.type = 0;
                            gob->clid_fn<ClidCallback>()(gob, &collisionRecord);
                        }
                        if (other->clid_fn<ClidCallback>()) {
                            CollisionEvent hit;
                            hit.code = 1;
                            hit.a = collisionRecord.b;
                            hit.b = collisionRecord.a;
                            hit.type = 0;
                            other->clid_fn<ClidCallback>()(other, &hit);
                        }
                        return 1;
                    }
                }
                hitBoxA++;
            }
        }
    }
    gob->set_hit_object(other);
    gob->set_hit_box(0);
    gob->set_hit_other_box(0);
    other->set_hit_object(gob);
    other->set_hit_box(0);
    other->set_hit_other_box(0);
    if (gob->clid_fn<ClidCallback>()) {
        collisionRecord.code = 0;
        collisionRecord.type = 0;
        gob->clid_fn<ClidCallback>()(gob, &collisionRecord);
    }
    if (other->clid_fn<ClidCallback>()) {
        CollisionEvent hit;
        hit.a = collisionRecord.b;
        hit.b = collisionRecord.a;
        hit.code = 0;
        hit.type = 0;
        other->clid_fn<ClidCallback>()(other, &hit);
    }
    return 1;
}
}