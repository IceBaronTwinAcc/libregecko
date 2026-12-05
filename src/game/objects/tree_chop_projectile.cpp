#include "gex/game/gob.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/game/collision.h"
#include "gex/engine/spatial_sound.h"
#include "gex/game/collision_api.h"
#include "gex/game/object_api.h"
#include "gex/game/ui_api.h"
#include "gex/engine/script_api.h"
#include "gex/engine/glob_runtime.h"

// --- tree_chop_projectile_clid_section ---
extern "C" {

void object_93_install_particle_overlay_for_tree(GXObject *, int);

void object_93_emit_directional_sparks(GXObject *, int);

void tree_chop_projectile_clid(GXObject *g, CollisionEvent *hit) {
    int *collisionBox;
    int boxTop;
    int boxLeft;
    int particleCount;
    unsigned int flipX;
    unsigned int flipY;
    unsigned int a;
    int sparkDirection;
    GXObject *hitObject;
    GXObject *particleObject;
    GXObFrame *hitFrame;
    int w;
    int h;
    [[maybe_unused]] int t;
    if (!hit->code || CLD_CheckAboveContour(g, hit))
        return;
    a = *g->hit_other_box() & 0xffff;
    if (a == 2 || a == 0) {
        sparkDirection = ((((g->gob_flags & 0x80000000 ? 4 : 0) + 2) << 5) + (g->gob_angle >> 21 << 5)) & 0xe0;
        hitObject = g->hit_object();
        hitObject->gob_flags2 |= 0x8000;
        if (hitObject->gob_flags & 0x400000) {
            if (!(hitObject->gob_flags2 & 0x10000)) {
                snd_play_object_sound_default(reinterpret_cast<void **>(g), 0x7f);
                AddVisualScoreFromTable(reinterpret_cast<void **>(hitObject), 0, 0);
                object_93_install_particle_overlay_for_tree(hitObject, sparkDirection);
            }
            if ((hitObject->gob_flags & 0x400000) && !(hitObject->gob_flags2 & 0x10000) &&
                (hitFrame = GOB_GetCurrentFrameWithDefault(hitObject)) != 0) {
                flipX = hitObject->gob_flags & 0x80000000;
                flipY = hitObject->gob_flags & 0x40000000;
                collisionBox = reinterpret_cast<int *>(hitFrame->data);
                while (collisionBox && static_cast<unsigned int>(collisionBox[0]) != 0x80000000u) {
                    boxLeft = flipX ? -collisionBox[2] : collisionBox[0];
                    w = flipX ? -collisionBox[0] : collisionBox[2];
                    boxTop = flipY ? -collisionBox[3] : collisionBox[1];
                    h = flipY ? -collisionBox[1] : collisionBox[3];
                    w = (w - boxLeft + 1) >> 16;
                    h = (h - boxTop + 1) >> 16;
                    particleCount = (h + 8) * (w + 8) / 64;
                    particleCount = particleCount < 3 ? particleCount : 3;
                    for (; particleCount > 0; particleCount--) {
                        particleObject = GOB_AddObject(
                            0x5c, (UTL_ReallyRandom(w) << 16) + hitObject->gob_xpos + boxLeft,
                            ((UTL_ReallyRandom(h) + 5) << 16) + hitObject->gob_ypos + boxTop, gScriptCurrentGlob);
                        if (particleObject) {
                            particleObject->gob_flags |= 0x8000;
                            particleObject->gob_maxxVel = hitObject->gob_maxxVel;
                            particleObject->gob_maxyVel = 0x7fffffff;
                            particleObject->gob_yVel = -0x3000;
                            particleObject->gob_currentFrameGroup = 0x1c;
                            particleObject->gob_currentFrameIndex = UTL_ReallyRandom32() & 7;
                            particleObject->gob_work0 = 3;
                            particleObject->gob_state = 0x30;
                            GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(particleObject),
                                                         reinterpret_cast<GXObject *>(hitObject));
                        }
                    }
                    collisionBox += 4;
                }
            }
        }
    }
    object_93_emit_directional_sparks(g, 0);
    GOB_RemoveObject(g);
}
}

// --- tree_chop_projectile_do_it_section ---
extern "C" {

unsigned int collision_probe_object_motion_for_tile_hit(GXObject *);
void object_93_emit_directional_sparks(GXObject *, int);

void tree_chop_projectile_do_it(GXObject *object) {
    uint32_t projectileFlags;
    int randomValue;
    unsigned int collisionHit;
    GXObject *spark;
    int animationTick;

    object->gob_xold = object->gob_xpos;
    object->gob_yold = object->gob_ypos;
    object->gob_oldFlags = object->gob_flags;
    object->gob_oldGroup = object->gob_currentFrameGroup;
    object->gob_oldIndex = object->gob_currentFrameIndex;
    object->gob_leftEdge = 0;
    projectileFlags = object->gob_flags2;
    object->gob_rightEdge = 0;
    object->gob_topEdge = 0;
    object->gob_bottomEdge = 0;
    projectileFlags = (((static_cast<int32_t>(projectileFlags) * 2 ^ projectileFlags) & 0x200) ^ projectileFlags);
    object->gob_flags2 = projectileFlags;
    object->gob_flags2 = (projectileFlags & 0xfffffeff);
    randomValue = OBI_CheckRemoveObject(reinterpret_cast<GXObject *>(object));
    if (randomValue == 0) {
        GOB_PhysicsStepX(object);
        GOB_PhysicsStepY(object);
        collisionHit = collision_probe_object_motion_for_tile_hit(object);
        if (collisionHit != 0) {
            object_93_emit_directional_sparks(object, 0);
            GOB_RemoveObject(object);
        }
        animationTick = object->gob_work0 + 1;
        object->gob_work0 = animationTick;
        if (2 <= animationTick) {
            object->gob_work0 = 0;
            object->gob_currentFrameIndex = object->gob_currentFrameIndex + 1;
        }
        if (--object->gob_work1 == 0) {
            randomValue = UTL_ReallyRandom(5);
            object->gob_work1 = randomValue + 1;
            spark = GOB_AddObject(0x5c, object->gob_xpos, object->gob_ypos, gScriptCurrentGlob);
            if (spark != nullptr) {
                spark->gob_flags |= 0x8000;
                spark->gob_maxyVel = 0x7fff0000;
                randomValue = UTL_ReallyRandom(0x40000);
                spark->gob_yVel = -randomValue;
                spark->gob_yAccl = 0x4000;
                spark->gob_currentFrameGroup = 0x1b;
                spark->gob_work0 = 6;
                spark->gob_state = 0x30;
                GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(spark), reinterpret_cast<GXObject *>(object));
            }
        }
    }
    if (object->gob_f114 == -1) {
        object->gob_f110 = 0;
    }
    object->gob_f114 = -1;
}
}

// --- tree_chop_projectile_draw_section ---
extern "C" {
extern "C" void tree_chop_projectile_draw(void *object) {
    GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(object));
}
}

// --- tree_chop_projectile_init_section ---
extern "C" {

extern "C" void tree_chop_projectile_init(GXObject *object) {
    object->gob_currentFrameGroup = 0x1a;
    int randomDelay = UTL_ReallyRandom(5);
    object->gob_work2 = 2;
    object->gob_removeRadius = 0x200000;
    object->gob_oldContourDist = static_cast<int32_t>(0xfff60000u);
    object->gob_work1 = randomDelay + 1;
}
}
