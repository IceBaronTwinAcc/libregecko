#include "gex/game/collision_api.h"
#include "gex/game/globals.h"
#include "gex/game/collision_records.h"
#include "gex/game/object.h"
#include "gex/game/collision.h"
typedef void (*ClidCallback)(GXObject *, CollisionEvent *);

extern "C" {
// VC4 orders commutative operands/registers by internal symbol numbering,
int CLD_CheckCollisionAngle(GXObject *gob, GXObject *other);
int CLD_CheckCollisionFunkyAngle(GXObject *gob, GXObject *other);

int CLD_CheckCollisionAngle(GXObject *gob, GXObject *other) {
    HitBox *hitBoxA;
    HitBox *hitBoxB;
    CFrame *frameA;
    CFrame *frameB;
    int leftA;
    int rightA;
    int topA;
    int bottomA;
    int rightB;
    CollisionEvent collisionRecord;
    int topB;
    int t;
    int bottomB;
    int leftB;

    gCollisionAngleCheckState++;
    if (!CLD_ComputeAngleEdges(gob, &collisionRecord.a))
        return 0;
    if (!CLD_ComputeAngleEdges(other, &collisionRecord.b))
        return 0;
    if (collisionRecord.a.right < collisionRecord.b.left || collisionRecord.a.bottom < collisionRecord.b.top ||
        collisionRecord.b.right < collisionRecord.a.left || collisionRecord.a.top > collisionRecord.b.bottom)
        return 0;
    gCollisionCandidatePairCount++;
    frameA = reinterpret_cast<CFrame *>(collisionRecord.a.frame);
    frameB = reinterpret_cast<CFrame *>(collisionRecord.b.frame);
    if (frameA->boxes) {
        hitBoxB = frameB->boxes;
        if (hitBoxB) {
            hitBoxA = frameA->boxes;
            while (hitBoxA->left != (int)0x80000000) {
                hitBoxB = frameB->boxes;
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
                if (collisionRecord.a.angle) {
                    if (collisionRecord.a.angle == 0x400000) {
                        int t = topA;
                        topA = leftA;
                        leftA = -bottomA;
                        bottomA = rightA;
                        rightA = -t;
                    } else if (collisionRecord.a.angle == 0x800000) {
                        t = topA;
                        topA = -bottomA;
                        bottomA = -t;
                        t = leftA;
                        leftA = -rightA;
                        rightA = -t;
                    } else if (collisionRecord.a.angle == 0xc00000) {
                        t = topA;
                        topA = -rightA;
                        rightA = bottomA;
                        bottomA = -leftA;
                        leftA = t;
                    }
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
                    if (collisionRecord.b.angle) {
                        if (collisionRecord.b.angle == 0x400000) {
                            t = topB;
                            topB = leftB;
                            leftB = -bottomB;
                            bottomB = rightB;
                            rightB = -t;
                        } else if (collisionRecord.b.angle == 0x800000) {
                            t = topB;
                            topB = -bottomB;
                            bottomB = -t;
                            t = leftB;
                            leftB = -rightB;
                            rightB = -t;
                        } else if (collisionRecord.b.angle == 0xc00000) {
                            t = topB;
                            topB = -rightB;
                            rightB = bottomB;
                            bottomB = -leftB;
                            leftB = t;
                        }
                    }
                    if (collisionRecord.b.x + leftB <= collisionRecord.a.x + rightA &&
                        collisionRecord.b.y + topB <= collisionRecord.a.y + bottomA &&
                        collisionRecord.b.x + rightB >= collisionRecord.a.x + leftA &&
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
                            hit.a = collisionRecord.b;
                            hit.b = collisionRecord.a;
                            hit.code = 1;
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