#include "gex/game/globals.h"
#include "gex/game/hit_area.h"
#include "gex/game/gob.h"
#define TracePrintf_Debug EngineDebug_TracePrintf_Debug
#include "gex/engine/debug.h"
#undef TracePrintf_Debug
#include "gex/game/object.h"
#include "gex/engine/quarter_sine.h"
#include "gex/game/encounter_scripts.h"

#include "gex/engine/globals.h"
#include "gex/game/core_api.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"
#include "gex/engine/script_api.h"

namespace {
GXObject *&orbiting_effect_primary_object() {
    return *reinterpret_cast<GXObject **>(&::gObjectOb258Pointer);
}
GXObject *&orbiting_effect_secondary_object() {
    return *reinterpret_cast<GXObject **>(&::gObjectOb258PointerSlot2);
}
} // namespace

// --- object_206_init ---
extern "C" {
int GEX_WidescreenWidth(void);
void CameraBarrierAdjustCamera(GXObject *, int, int);
}

extern "C" void object_206_init(GXObject *object) {
    int initialX = object->gob_xpos;
    object->gob_work4 = initialX - gCameraXPosition;
    object->gob_work5 = object->gob_ypos - gCameraYPosition;
    object->gob_work6 = gCameraXPosition;
    object->gob_work7 = gCameraYPosition;
    if (gCurrentLevelIndex == 0x3c && object->gob_work0 == 0) {
        object->gob_xpos = initialX + 0x10000;
    }
    GOB_SetObjectDisplayPriority(reinterpret_cast<GXObject *>(object), 9);
    CameraBarrierAdjustCamera(object, 0x1400000, 1);
}

// --- object_215_init_stub ---
extern "C" {
void object_215_init_stub(void)

{
    return;
}
}

// --- object_229_advance_secondary_animation ---
extern "C" {
extern "C" void object_229_advance_secondary_animation(GXObject *gob) {
    if (gob->gob_currentFrameGroup == 0xc)
        gob->gob_lastDrawFrame = 0;
    DefDoIt(gob);
}
}

// --- object_229_draw_beam ---
#define BNEG(a) ((int)(0U - (unsigned int)(a)))
#define BPHASE(a) ((int)((unsigned int)(a) + 64U))
#define BQ(a)                                                                                                          \
    ((a) > 128 ? -((a) - 128 > 64 ? gex::quarter_sine(256, -(a)) : gex::quarter_sine(-128, (a)))                       \
               : ((a) > 64 ? gex::quarter_sine(128, -(a)) : gex::quarter_sine(0, (a))))
#define BS(a) ((a) < 0 ? -((a) < -256 ? BQ(BNEG(a) % 256) : BQ(BNEG(a))) : ((a) > 256 ? BQ((a) % 256) : BQ(a)))
#define BC(a)                                                                                                          \
    (BPHASE(a) < 0                                                                                                     \
         ? -(BPHASE(a) < -256                                                                                          \
                 ? BQ(BNEG(BPHASE(a)) % 256)                                                                           \
                 : (BPHASE(a) < -128                                                                                   \
                        ? -(BPHASE(a) < -192 ? gex::quarter_sine(320, (a)) : gex::quarter_sine(-192, BNEG(a)))         \
                        : (BPHASE(a) < -64 ? gex::quarter_sine(192, (a)) : gex::quarter_sine(-64, BNEG(a)))))          \
         : (BPHASE(a) > 256                                                                                            \
                ? BQ(BPHASE(a) % 256)                                                                                  \
                : (BPHASE(a) > 128                                                                                     \
                       ? -(BPHASE(a) > 192 ? gex::quarter_sine(192, BNEG(a)) : gex::quarter_sine(-64, (a)))            \
                       : (BPHASE(a) > 64 ? gex::quarter_sine(64, BNEG(a)) : gex::quarter_sine(64, (a))))))
struct BeamScratch {
    int nearX;
    int nearY;
    int farX;
    int farY;
};
struct BeamHotSpot {
    int x;
    int y;
};
extern "C" {

void GOB_DisplayCelToQuad(GXObject *, int, int, int, int, int, int, int, int, int);
void graphics_drawing_secondary(GXObject *gob, unsigned int beamAngle) {
    BeamScratch scratch;
    BeamHotSpot hotspot;
    int beamStartX, beamEndXOrSavedFrameGroup, beamCalculationValue, projectedStartX, projectedNearX, projectedFarX,
        projectedFarY, projectedEndX;
    [[maybe_unused]] unsigned int unusedScratchA, unusedScratchB;
    [[maybe_unused]] GXObject *spawnedBeamObject, *unusedSpawnedObject;
    beamStartX = GOB_GetHotSpot(reinterpret_cast<GXObject *>(gob), 0, 0, &hotspot.x, &hotspot.y);
    if (beamStartX == 0)
        return;
    beamStartX = hotspot.x + gob->gob_xpos;
    hotspot.y += gob->gob_ypos;
    scratch.nearY = hotspot.y + 0x10000;
    scratch.nearX = ((-(unsigned int)((gob->gob_flags & 0x80000000U) == 0) & 0x20000) - 0x10000) + beamStartX;
    beamEndXOrSavedFrameGroup = BC((int)beamAngle) >> 8;
    if (beamEndXOrSavedFrameGroup == 0)
        beamEndXOrSavedFrameGroup = 1;
    beamCalculationValue = BS((int)beamAngle);
    beamCalculationValue =
        ((beamCalculationValue << 8) / beamEndXOrSavedFrameGroup >> 8) * ((0x2400000 - hotspot.y) >> 8);
    beamEndXOrSavedFrameGroup = -beamCalculationValue;
    if ((gob->gob_flags & 0x80000000U) != 0)
        beamEndXOrSavedFrameGroup = beamCalculationValue;
    beamEndXOrSavedFrameGroup += beamStartX;
    scratch.farX = beamEndXOrSavedFrameGroup - 0x60000;
    gBeamSegmentEndX = beamEndXOrSavedFrameGroup - 0x30000;
    gBeamSegmentStartX = beamStartX;
    gBeamSegmentStartY = hotspot.y;
    gBeamSegmentEndY = 0x2400000;
    hotspot.x = beamStartX;
    hotspot.y = gBeamSegmentStartY;
    scratch.farY = gBeamSegmentStartY;
    spawnedBeamObject = GOB_AddObject(0x5c, beamEndXOrSavedFrameGroup - 0x30000, 0x2400000, gScriptCurrentGlob);
    if (spawnedBeamObject != nullptr) {
        spawnedBeamObject->gob_flags |= 0x8000;
        spawnedBeamObject->gob_maxyVel = 0x7fff0000;
        beamCalculationValue = UTL_ReallyRandom(0x40000);
        spawnedBeamObject->gob_yVel = -beamCalculationValue;
        spawnedBeamObject->gob_yAccl = 0x4000;
        spawnedBeamObject->gob_currentFrameGroup = 0x1b;
        spawnedBeamObject->gob_work0 = 6;
        spawnedBeamObject->gob_state = 0x30;
        spawnedBeamObject->gob_flags2 |= 0x40;
        GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(spawnedBeamObject),
                                     reinterpret_cast<GXObject *>(gob));
    }
    if (gObject233CameraDepthScale < 0x11)
        beamCalculationValue = 0x10000000;
    else
        beamCalculationValue = (int)(0x10000000 / (gObject233CameraDepthScale >> 4));
    beamCalculationValue >>= 8;
    projectedStartX = (((beamStartX - gCameraDepthScaleOriginX) >> 8) * beamCalculationValue - gCameraXPosition) +
                      gCameraDepthScaleOriginX + gCameraWorldOffsetX;
    projectedEndX =
        (((beamEndXOrSavedFrameGroup - gCameraDepthScaleOriginX) >> 8) * beamCalculationValue - gCameraXPosition) +
        gCameraDepthScaleOriginX + gCameraWorldOffsetX;
    projectedNearX = (((scratch.nearX - gCameraDepthScaleOriginX) >> 8) * beamCalculationValue - gCameraXPosition) +
                     gCameraDepthScaleOriginX + gCameraWorldOffsetX;
    projectedFarX = (((scratch.farX - gCameraDepthScaleOriginX) >> 8) * beamCalculationValue - gCameraXPosition) +
                    gCameraDepthScaleOriginX + gCameraWorldOffsetX;
    projectedFarY = (((scratch.farY - gCameraDepthScaleOriginY) >> 8) * beamCalculationValue - gCameraYPosition) +
                    gCameraWorldOffsetY + gCameraDepthScaleOriginY;
    beamStartX = (((scratch.nearY - gCameraDepthScaleOriginY) >> 8) * beamCalculationValue - gCameraYPosition) +
                 gCameraWorldOffsetY + gCameraDepthScaleOriginY;
    scratch.farX = (((0x2400000 - gCameraDepthScaleOriginY) >> 8) * beamCalculationValue - gCameraYPosition) +
                   gCameraWorldOffsetY + gCameraDepthScaleOriginY;
    scratch.nearX = gob->gob_currentFrameIndex;
    beamEndXOrSavedFrameGroup = gob->gob_currentFrameGroup;
    scratch.nearY = gob->gob_ypos;
    scratch.farY = gob->gob_xpos;
    gob->gob_currentFrameGroup = 0x12;
    gob->gob_currentFrameIndex = 0;
    GOB_DisplayCelToQuad(gob, 0, projectedStartX, projectedFarY, projectedNearX, beamStartX, projectedEndX,
                         scratch.farX, projectedFarX, scratch.farX);
    gob->gob_currentFrameGroup = beamEndXOrSavedFrameGroup;
    gob->gob_currentFrameIndex = scratch.nearX;
    gob->gob_xpos = scratch.farY;
    gob->gob_ypos = scratch.nearY;
}
}

// --- object_229_spawn_group_17_animation_at_hotspot ---
extern "C" {
void object_229_spawn_group_17_animation_at_hotspot(GXObject *gob) {
    int x;
    int y;
    GXObject *spawned;
    [[maybe_unused]] EntityScript *script;
    if (GOB_GetHotSpot(reinterpret_cast<GXObject *>(gob), 0, 0, &x, &y)) {
        x += gob->gob_xpos;
        y += gob->gob_ypos;
        spawned = GOB_AddObject(0xe5, x, y, gob->load_data());
        if (spawned) {
            spawned->gob_currentFrameGroup = 0x11;
            spawned->gob_currentFrameIndex = 0;
            spawned->set_doit_fn(DefDoIt);
            if (gob->gob_work4 == 1)
                spawned->gob_scripts[0] = to_entity_script(encounter_scripts[encounter_primary_scripts + 20]);
            else if (gob->gob_work4 == 2)
                spawned->gob_scripts[0] = to_entity_script(encounter_scripts[encounter_primary_scripts + 21]);
            else
                spawned->gob_scripts[0] = to_entity_script(encounter_scripts[encounter_primary_scripts + 22]);
            spawned->gob_removeRadius = 0x30000000;
        }
    }
}
}

// --- object_229_spawn_secondary_animation_at_position ---

extern "C" void object_229_advance_secondary_animation(GXObject *);

extern "C" void object_229_spawn_secondary_animation_at_position(GXObject *sourceObject, int x, int y) {
    GXObject *spawnedObject;

    spawnedObject = GOB_AddObject(0xe5, x, y, sourceObject->load_data());
    if (spawnedObject != 0) {
        spawnedObject->gob_currentFrameGroup = 0xd;
        spawnedObject->gob_currentFrameIndex = 0;
        spawnedObject->set_doit_fn(object_229_advance_secondary_animation);
        store_entity_script(&spawnedObject->gob_scripts[0], encounter_scripts[encounter_primary_scripts + 26]);
        spawnedObject->gob_removeRadius = 0x30000000;
    }
}

// --- object_229_spawn_spinning_emitter_at_hotspot ---
extern "C" {

void object_229_update_spinning_emitter(GXObject *gob);
void object_229_spawn_spinning_emitter_at_hotspot(GXObject *gob) {
    int x;
    int y;
    GXObject *spawned;
    if (GOB_GetHotSpot(reinterpret_cast<GXObject *>(gob), 0, 0, &x, &y)) {
        x += gob->gob_xpos;
        y += gob->gob_ypos;
        spawned = GOB_AddObject(0xe5, x, y, gob->load_data());
        if (spawned) {
            gObjectEncounterEmitterCameraTarget = spawned;
            spawned->gob_currentFrameGroup = 0xe;
            spawned->gob_currentFrameIndex = 0;
            spawned->set_doit_fn(object_229_update_spinning_emitter);
            if (*gObjectOb229ItPointer == 6)
                spawned->gob_scripts[0] = to_entity_script(encounter_scripts[encounter_primary_scripts + 3]);
            else
                spawned->gob_scripts[0] = to_entity_script(encounter_scripts[encounter_primary_scripts + 4]);
            spawned->gob_flags = gob->gob_flags;
            spawned->gob_removeRadius = 0x30000000;
            spawned->gob_flags2 |= 0x40;
        }
    }
}
}

// --- object_229_step_animation_event_stream ---
extern "C" {
// VC4 orders commutative operands/registers by internal symbol numbering,

extern void *SCRIPT_DoEvent(GXObject *, EncounterScript *, void *, int);
}

extern "C" int object_229_step_animation_event_stream(GXObject *object, int animationIndex) {
    void *animationEventStream;

    if (animationIndex == 4) {
        gObject206287IntroductionActive = 1;
    }
    {
        int previousAnimationIndex = gObjectInitializationState;
        if (previousAnimationIndex != animationIndex) {
            object->gob_scripts[0] = encounter_scripts[animationIndex];
        }
    }
    animationEventStream = SCRIPT_DoEvent(object, &object->gob_scripts[0], object->script_ptr(0), 0);
    object->set_script_ptr(0, animationEventStream);
    gObjectInitializationState = animationIndex;
    if (object->script_ptr(0) == nullptr) {
        object->gob_scripts[0] = encounter_scripts[animationIndex];
        return 1;
    }
    return 0;
}

// --- object_229_test_beam_player_contact ---

typedef struct GXObFrame {
    int left;
    int top;
    int right;
    int bottom;
    GXHitArea *areas;
} GXObFrame;
extern "C" {

GXObFrame *GOB_GetCurrentFrameWithDefault(GXObject *gob);
int collision_check_segment_against_object_box(GXObject *gob, int top, int bottom, int left, int right, int a, int b,
                                               int c, int d);
int object_229_test_beam_player_contact(void) {
    GXObFrame *frame;
    GXHitArea *area;
    int left;
    int right;
    int top;
    int bottom;
    unsigned int flip;
    frame = GOB_GetCurrentFrameWithDefault(gPlayerObject);
    top = frame->top;
    bottom = frame->bottom;
    flip = gPlayerObject->gob_flags & 0x80000000;
    if (flip)
        right = -frame->left;
    else
        right = frame->right;
    if (flip)
        left = -frame->right;
    else
        left = frame->left;
    if (collision_check_segment_against_object_box(gPlayerObject, top, bottom, left, right, gBeamSegmentStartX,
                                                   gBeamSegmentStartY, gBeamSegmentEndX, gBeamSegmentEndY)) {
        for (area = frame->areas; area->gxha_left != (int)0x80000000; area++) {
            if (gPlayerObject->gob_flags & 0x80000000) {
                left = -area->gxha_right;
                right = -area->gxha_left;
            } else {
                left = area->gxha_left;
                right = area->gxha_right;
            }
            if (gPlayerObject->gob_flags & 0x40000000) {
                top = -area->gxha_bottom;
                bottom = -area->gxha_top;
            } else {
                top = area->gxha_top;
                bottom = area->gxha_bottom;
            }
            if (collision_check_segment_against_object_box(gPlayerObject, top, bottom, left, right, gBeamSegmentStartX,
                                                           gBeamSegmentStartY, gBeamSegmentEndX, gBeamSegmentEndY))
                return 1;
        }
    }
    return 0;
}
}

// --- object_229_update_spinning_emitter ---
extern "C" {
extern "C" void object_229_update_spinning_emitter(GXObject *object) {
    object->gob_angle = static_cast<int32_t>((((unsigned int)object->gob_angle + 0x1e0000) & 0xff0000));
    effect_spawn_particle_for_object_229_or_234(object, 0);
    DefDoIt(object);
}
}

// --- object_233_update ---
extern "C" {
void graphics_drawing_primary(GXObject *first, GXObject *second, GXObject *third);
void object_233_update(void) {
    switch (gCameraZoomTransitionMode) {
    case 0x65:
        graphics_drawing_primary(gPlayerObject, 0, 0);
        return;
    case 0x66:
        graphics_drawing_primary(gObjectEncounterController, 0, 0);
        return;
    case 0x67:
        if (gObjectEncounterFocusTarget) {
            graphics_drawing_primary(gObjectEncounterFocusTarget, 0, 0);
            return;
        }
        break;
    case 0x68:
        graphics_drawing_primary(gPlayerObject, gObjectEncounterController, gObjectEncounterEmitterCameraTarget);
        return;
    case 0x69:
        graphics_drawing_primary(gPlayerObject, 0, 0);
        return;
    case 0x6a:
        graphics_drawing_primary(gPlayerObject, 0, 0);
        break;
    default:
        graphics_drawing_primary(gPlayerObject, gObjectEncounterController, gObjectEncounterEmitterCameraTarget);
        return;
    }
}
}

// --- object_258_spawn_auxiliary_objects ---
extern "C" {

extern "C" GXObject *GOB_AddObjectByIndex(int, int, int, unsigned int);

extern "C" void object_remove_after_timed_steps(GXObject *);

extern "C" void object_258_spawn_auxiliary_objects(GXObject *object) {
    GXObject *spawnedObject =
        GOB_AddObject(0x102, orbiting_effect_secondary_object()->gob_xpos, orbiting_effect_secondary_object()->gob_ypos,
                      orbiting_effect_secondary_object()->load_data());
    if (spawnedObject != nullptr) {
        spawnedObject->gob_currentFrameGroup = 8;
        spawnedObject->gob_currentFrameIndex = 0;
        spawnedObject->set_doit_fn(&object_remove_after_timed_steps);
        spawnedObject->set_clid_fn(static_cast<GXClidCallback>(nullptr));
        spawnedObject->gob_work5 = orbiting_effect_secondary_object()->gob_work5;
        object->gob_work6 = 3;
        GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(object), reinterpret_cast<GXObject *>(gPlayerObject));
    }
    spawnedObject = GOB_AddObjectByIndex(0x72, orbiting_effect_secondary_object()->gob_xpos,
                                         orbiting_effect_secondary_object()->gob_ypos,
                                         static_cast<unsigned int>(object->gob_work7));
    if (spawnedObject != nullptr) {
        orbiting_effect_primary_object() = spawnedObject;
        spawnedObject->gob_work5 = 3;
        GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(spawnedObject),
                                     reinterpret_cast<GXObject *>(orbiting_effect_secondary_object()));
    }
    CollectAnItem(3);
}
}

// --- object_284_init ---
extern "C" {
void object_284_init(GXObject *gob, int ignored) {
    if (ignored == 0) {
        gob->gob_xpos &= 0xffe00000;
        gob->gob_ypos &= 0xffe00000;
    }
}
}

// --- object_287_init ---
extern "C" {
extern int gObject287ParticleActive[];
extern int gObject287SpawnThreshold;

extern "C" void object_287_init(GXObject *object) {
    int i;
    for (i = 0; i < 0x40; i++) {
        gObject287ParticleActive[i] = 0;
    }
    object->gob_currentFrameGroup = 2;
    object->gob_currentFrameIndex = 0;
    gObject287SpawnThreshold = object->gob_work0;
}
}

// --- object_287_update ---
extern "C" {
extern int gObject287SpawnThreshold;
extern int gObject287ParticleActive[];
void object_287_update(void) {
    int randomValue = crt_generate_rand() % 100;
    int spawnCount;
    if (randomValue - gObject287SpawnThreshold > 0)
        spawnCount = 0;
    else
        spawnCount = ((gObject287SpawnThreshold - randomValue) >> 3) + 1;
    for (int i = 0; i < 64; i++) {
        if (gObject287ParticleActive[i]) {
            gObject287ParticleX[i] += gObject287ParticleVelocityX[i];
            gObject287ParticleY[i] += gObject287ParticleVelocityY[i];
            if (gObject287ParticleX[i] < gCameraXPosition - 0xa0000 ||
                gObject287ParticleY[i] > gCameraYPosition + 0xfa0000)
                gObject287ParticleActive[i] = 0;
        } else if (spawnCount) {
            spawnCount--;
            int particleSpeed = crt_generate_rand() % 0x80000;
            int edgePosition = crt_generate_rand() % (320 + 240);
            gObject287ParticleActive[i] = 1;
            if (edgePosition >= 320)
                gObject287ParticleX[i] = gCameraXPosition + (320 << 16);
            else
                gObject287ParticleX[i] = (edgePosition << 16) + gCameraXPosition;
            if (edgePosition >= 320)
                gObject287ParticleY[i] = ((edgePosition - 320) << 16) + gCameraYPosition;
            else
                gObject287ParticleY[i] = gCameraYPosition;
            gObject287ParticleVelocityX[i] = -0x100000 - particleSpeed;
            gObject287ParticleVelocityY[i] = particleSpeed + 0x100000;
            gObject287ParticleFrame[i] = particleSpeed >> 17;
        }
    }
}
}

// --- object_288_draw_stub ---
extern "C" {
extern "C" void object_288_draw_stub() {}
}

// --- object_288_init_stub ---
extern "C" {
extern "C" void object_288_init_stub() {}
}
