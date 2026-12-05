#include "gex/game/collision_api.h"
#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/game/collision.h"
#include "gex/game/object_api.h"
#include "gex/engine/script_api.h"

// --- effect_advance_short_lived_particle ---

extern "C" void effect_advance_short_lived_particle(GXObject *particle) {
    if (gObject315DiveFrameCounter % 2 == 0) {
        particle->gob_currentFrameIndex++;
    }
    if (particle->gob_currentFrameIndex == 5) {
        GOB_RemoveMapObject(reinterpret_cast<GXObject *>(particle));
    }
    particle->gob_xpos += particle->gob_xVel;
    particle->gob_ypos += particle->gob_yVel;
}

// --- effect_spawn_object_removal_particle_burst ---
extern "C" int gObjectEffectParticleOffsets[];

extern "C" void effect_spawn_object_removal_particle_burst(GXObject *sourceObject) {
    int particleIndex = 0;
    int *particleData = gObjectEffectParticleOffsets;
    int ebp = 0x19;
    int randomVelocityIndex;
    GXObject *particle;

    do {
        randomVelocityIndex = UTL_ReallyRandom(4);
        sourceObject->gob_work1 = randomVelocityIndex + 2;
        particle = GOB_AddObject(0x5c, sourceObject->gob_xpos, sourceObject->gob_ypos, gScriptCurrentGlob);
        if (particle != 0) {
            particle->gob_flags = particle->gob_flags | 0xc000;
            particle->gob_maxxVel = 0x7fff0000;
            particle->gob_xVel = particleData[0];
            particle->gob_maxyVel = 0x7fff0000;
            particle->gob_yVel = particleData[1];
            particle->gob_yAccl = 0x6000;
            particle->gob_currentFrameGroup = 0x21;
            particle->gob_currentFrameIndex = particleIndex + 1;
            particle->gob_rect = sourceObject->gob_rect;
            particle->gob_flashTime = ebp;
            particle->gob_state = 0x40;
            GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(particle),
                                         reinterpret_cast<GXObject *>(sourceObject));
        }
        ebp = ebp - 2;
        particleData = particleData + 2;
        particleIndex = particleIndex + 1;
    } while (particleData < gObjectEffectParticleOffsets + 30);
}

// --- effect_spawn_tail_whack_impact_at_contact ---
typedef struct AngleBoxPair {
    int unk0;
    int unk4;
    AngleEdges first;
    AngleEdges second;
} AngleBoxPair;

extern "C" {
void effect_spawn_tail_whack_impact_at_position(GXObject *gob, int x, int y);
void effect_spawn_tail_whack_impact_at_contact(GXObject *gob, AngleBoxPair *pair) {
    AngleEdges box;
    int x1;
    int y1;
    int x2;
    int y2;
    int swap;
    if (!pair) {
        if (CLD_ComputeAngleEdges(gob, &box))
            effect_spawn_tail_whack_impact_at_position(gob, ((box.right - box.left) >> 1) + box.left,
                                                       ((box.bottom - box.top) >> 1) + box.top);
    } else {
        x1 = ((pair->first.right - pair->first.left) >> 1) + pair->first.left;
        y1 = ((pair->first.bottom - pair->first.top) >> 1) + pair->first.top;
        x2 = ((pair->second.right - pair->second.left) >> 1) + pair->second.left;
        y2 = ((pair->second.bottom - pair->second.top) >> 1) + pair->second.top;
        if (x2 < x1) {
            swap = x1;
            x1 = x2;
            x2 = swap;
        }
        if (y2 < y1) {
            swap = y1;
            y1 = y2;
            y2 = swap;
        }
        effect_spawn_tail_whack_impact_at_position(gob, ((x2 - x1) >> 1) + x1, ((y2 - y1) >> 1) + y1);
    }
}
}

// --- effect_spawn_tail_whack_impact_at_position ---

extern "C" int gObjectEffectParticleAnimationFrame;
extern "C" int gObjectEffectParticleAnimationDelay;

extern "C" void effect_spawn_tail_whack_impact_at_position(GXObject *parentObject, int x, int y) {
    GXObject *impactObject = GOB_AddObject(0x5c, x, y, gScriptCurrentGlob);
    if (impactObject) {
        impactObject->gob_currentFrameGroup = static_cast<int32_t>(0x19);
        impactObject->gob_state |= 0x46;
        impactObject->gob_work4 = static_cast<int32_t>(gObjectEffectParticleAnimationFrame);
        impactObject->gob_work6 = static_cast<int32_t>(gObjectEffectParticleAnimationFrame);
        impactObject->gob_flashTime = static_cast<int32_t>(gObjectEffectParticleAnimationDelay);
        GOB_SetObjectDisplayPriority(reinterpret_cast<GXObject *>(impactObject), 8);
        if ((parentObject->gob_flags2 & 0x40) != 0) {
            impactObject->gob_flags2 |= 0x40;
        }
    }
}
