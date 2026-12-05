#include "gex/game/gob.h"
#include "gex/engine/audio_api.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/game/collision.h"
#include "gex/engine/spatial_sound.h"
#include "gex/game/collision_api.h"
#include "gex/game/object_api.h"
#include "gex/engine/script_api.h"

// --- tree_burning_projectile_clid_section ---
extern "C" {

extern "C" int CLD_ComputeAngleEdges(GXObject *, AngleEdges *);

extern "C" void object_95_tick_timed_overlay_removal(GXObject *);
extern "C" void object_95_handle_overlay_platform_contact(GXObject *, CollisionEvent *);
extern "C" void tree_burning_projectile_clid(GXObject *object, CollisionEvent *collisionData) {
    int collisionCheckResult;
    unsigned int collisionType;
    GXObject *contactObject;
    GXObject *particle;
    int *particleData;
    AngleEdges edgeData;
    int overlayActivated;
    if (collisionData->code != 0) {
        collisionCheckResult = CLD_CheckAboveContour(object, collisionData);
        if (collisionCheckResult == 0) {
            overlayActivated = 0;
            collisionType = static_cast<uint32_t>(*object->hit_other_box()) & 0xffff;
            if ((collisionType == 2 || collisionType == 0) &&
                (contactObject = object->hit_object(), (contactObject->gob_flags & 0x00400000) != 0)) {
                VFX_Play(0x4f);
                snd_play_object_sound_default(reinterpret_cast<void **>(contactObject), 0x7c);
                object_enable_palette_overlay_from_root(contactObject);
                object->gob_xpos = contactObject->gob_xpos;
                object->gob_ypos = contactObject->gob_ypos - 0x2d0000;
                collisionCheckResult = CLD_ComputeAngleEdges(contactObject, &edgeData);
                if (collisionCheckResult != 0) {
                    object->gob_xpos = edgeData.left + ((edgeData.right - edgeData.left) + 1) / 2;
                    object->gob_ypos = edgeData.top + ((edgeData.bottom - edgeData.top) + 1) / 2;
                }
                object->set_doit_fn(&object_95_tick_timed_overlay_removal);
                object->gob_currentFrameIndex = 0;
                object->gob_xScale = 0x10000;
                object->gob_yScale = 0x10000;
                object->gob_angle = 0;
                object->set_draw_fn(&object_draw_default_frame_callback);
                object->set_clid_fn(&object_95_handle_overlay_platform_contact);
                overlayActivated = 1;
                object->set_plut(nullptr);
                object->gob_work1 = 1;
                object->set_work_ptr_slot(2, contactObject);
                object->gob_currentFrameGroup = 0x21;
                object->gob_rect = 0x90c090c1u;
                object->gob_work0 = 0x78;
                {
                    GXObject *childObject = contactObject->child();
                    if (contactObject->gob_type != 0x25)
                        while (childObject) {
                            contactObject = childObject;
                            childObject = contactObject->child();
                        }
                    GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(object),
                                                 reinterpret_cast<GXObject *>(contactObject));
                }
                CLD_SetObjectCollisionType(reinterpret_cast<GXObject *>(object), 3);
            }
            extern int gObject95SparkBurstParticleData[32];
            particleData = gObject95SparkBurstParticleData + 1;
            do {
                particle = GOB_AddObject(0x5c, object->gob_xpos + particleData[-1], object->gob_ypos + *particleData,
                                         gScriptCurrentGlob);
                if (particle != nullptr) {
                    particle->gob_flags |= 0xc000;
                    particle->gob_maxxVel = 0x7fff0000;
                    particle->gob_xVel = particleData[1];
                    particle->gob_maxyVel = 0x7fff0000;
                    particle->gob_yVel = particleData[2];
                    particle->gob_currentFrameGroup = 0x20;
                    particle->gob_work0 = 3;
                    particle->gob_state = 0x30;
                    GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(particle),
                                                 reinterpret_cast<GXObject *>(object));
                }
                particleData = particleData + 4;
            } while (particleData < gObject95SparkBurstParticleData + 33);
            if (!overlayActivated)
                GOB_RemoveObject(object);
        }
    }
}
}

// --- tree_burning_projectile_do_it_section ---
extern "C" {

int collision_probe_object_motion_for_tile_hit(GXObject *gob);
void object_93_emit_directional_sparks(GXObject *gob, int flag);

void tree_burning_projectile_do_it(GXObject *gob) {
    GXObject *spark;
    gob->gob_xold = gob->gob_xpos;
    gob->gob_yold = gob->gob_ypos;
    gob->gob_oldFlags = gob->gob_flags;
    gob->gob_oldGroup = gob->gob_currentFrameGroup;
    gob->gob_oldIndex = gob->gob_currentFrameIndex;
    gob->gob_leftEdge = 0;
    gob->gob_rightEdge = 0;
    gob->gob_topEdge = 0;
    gob->gob_bottomEdge = 0;
    gob->gob_flags2 = (gob->gob_flags2 & ~0x200u) | ((gob->gob_flags2 & 0x100u) << 1);
    gob->gob_flags2 &= ~0x100u;
    if (!OBI_CheckRemoveObject(reinterpret_cast<GXObject *>(gob))) {
        GOB_PhysicsStepX(gob);
        GOB_PhysicsStepY(gob);
        if (collision_probe_object_motion_for_tile_hit(gob)) {
            object_93_emit_directional_sparks(gob, 1);
            GOB_RemoveObject(gob);
        }
        if (++gob->gob_work0 >= 2) {
            gob->gob_work0 = 0;
            gob->gob_currentFrameIndex += 1;
        }
        if (!--gob->gob_work1) {
            gob->gob_work1 = UTL_ReallyRandom(4) + 2;
            spark = GOB_AddObject(0x5c, gob->gob_xpos + (((UTL_ReallyRandom(7) - 3) << 15) - gob->gob_xVel) * 2,
                                  gob->gob_ypos + (((UTL_ReallyRandom(7) - 3) << 15) - gob->gob_yVel) * 2,
                                  gScriptCurrentGlob);
            if (spark) {
                spark->gob_flags |= 0xc000;
                spark->gob_maxxVel = 0x7fff0000;
                spark->gob_xVel = gob->gob_xVel >> 3;
                spark->gob_maxyVel = 0x7fff0000;
                spark->gob_yVel = gob->gob_yVel >> 3;
                spark->gob_currentFrameGroup = 0x20;
                spark->gob_work0 = 3;
                spark->gob_state = 0x30;
                GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(spark), reinterpret_cast<GXObject *>(gob));
            }
        }
    }
    if (gob->gob_f114 == -1)
        gob->gob_f110 = 0;
    gob->gob_f114 = -1;
}
}

// --- tree_burning_projectile_draw_section ---
extern "C" {
extern "C" void tree_burning_projectile_draw(void *object) {
    GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(object));
}
}

// --- tree_burning_projectile_init_section ---
extern "C" {

extern "C" int tree_burning_projectile_init(GXObject *object) {
    int sparkDelay;
    object->gob_currentFrameGroup = 0x1f;
    sparkDelay = UTL_ReallyRandom(4) + 2;
    object->gob_removeRadius = 0x200000;
    object->gob_oldContourDist = static_cast<int32_t>(0xfff60000u);
    object->gob_work2 = 2;
    object->gob_work1 = sparkDelay;
    return sparkDelay;
}
}
