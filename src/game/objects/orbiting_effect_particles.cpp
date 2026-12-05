#include "gex/game/globals.h"
#include "gex/game/hit_area.h"
#include "gex/game/object.h"
#include "gex/game/gob.h"
#include "gex/engine/quarter_sine.h"
#include "gex/engine/audio_api.h"
#include "gex/engine/spatial_sound.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"

namespace {
GXObject *&orbiting_effect_secondary_object() {
    return *reinterpret_cast<GXObject **>(&::gObjectOb258PointerSlot2);
}
GXObject *&camera_scroll_effect_object() {
    return *reinterpret_cast<GXObject **>(&::gObjectOb259Pointer);
}
GXObject **orbiting_effect_particle_objects() {
    return reinterpret_cast<GXObject **>(&::gObject258TrackedEffectObjects[0]);
}
} // namespace

// --- orbiting_effect_particles_clid_section ---

extern "C" {

void orbiting_effect_particles_clid(GXObject *gob, int *event) {
    unsigned int mine;
    unsigned int theirs;
    unsigned int kind;
    if (!*event)
        return;
    if (gob->gob_flashTime > 0)
        return;
    if (gob->gob_work1 <= 0x10 || gob->gob_work1 >= 0x70)
        return;
    mine = reinterpret_cast<const GXHitArea *>(gob->hit_box())->gxha_left & 0xffff;
    theirs = reinterpret_cast<const GXHitArea *>(gob->hit_other_box())->gxha_left & 0xffff;
    kind = (gob->hit_object()->gob_flags & 0xf00) >> 8;
    if (kind == 2 && !gPlayerCollisionResponsePending && (theirs == mine || mine == 1)) {
        PlayerDamage();
        return;
    }
    if ((gPlayerCollisionResponsePending && kind == 2) || mine == 2 || theirs == 1) {
        if (theirs != 3) {
            snd_play_object_sound_default(reinterpret_cast<void **>(orbiting_effect_secondary_object()), 0x115);
            gob->gob_currentFrameIndex = 0;
        }
    }
}
}

// --- orbiting_effect_particles_do_it_section ---

extern "C" void orbiting_effect_particles_do_it(void) {
    GXObject **slot;
    GXObject *relatedObject;
    int i, j, previousAngle, angleStep, angleDirectionStep, rotationEnabled;
    unsigned cur;

    if (gObject258EffectActive) {
        if (!(gGameFrameCounter & 15))
            SND_PlaySoundNoPosition(0x112, 0xa0);
        gObject258EffectYPosition -= 0x20000;
        if (gObject258EffectYPosition <= 0) {
            gObject258EffectYPosition = 0;
            gObject258EffectPhase = 1;
            gObject258EffectActive = 0;
            gObject258EffectInitialized = 1;
            gObject258EffectVariant = 0;
            orbiting_effect_secondary_object()->gob_work3 = 201;
            for (slot = orbiting_effect_particle_objects(); slot != orbiting_effect_particle_objects() + 6; ++slot)
                (*slot)->gob_flashTime = 0;
        }
    }
    if (gObject258EffectScale) {
        gObject258EffectOffsetX += gObject258EffectOffsetY;
        gObject258EffectYPosition += gObject258EffectOffsetX;
        if (gObject258EffectYPosition > 0xDC0000) {
            for (slot = orbiting_effect_particle_objects(); slot != orbiting_effect_particle_objects() + 6; ++slot)
                (*slot)->gob_currentFrameIndex = 0;
            gObject258EffectYPosition = 0xDC0000;
            gObject258EffectScale = 0;
            orbiting_effect_secondary_object()->gob_work3 = 201;
        }
    }
    if (gObject258EffectInitialized) {
        if (gObject261EffectActive) {
            gObjectOb261SwingAngle++;
            if (gObjectOb261SwingAngle > 52) {
                gObjectOb261SwingAngle = 52;
                gObject258EffectVariant = 1;
            }
        } else {
            gObjectOb261SwingAngle--;
            if (gObjectOb261SwingAngle < -52) {
                gObjectOb261SwingAngle = -52;
                gObject261EffectActive = 1;
            }
        }
    }
    if (gObject258EffectDrawState) {
        gObject258EffectFrame += gObject258EffectLoopState;
        gObjectOb261EffectScale += gObject258EffectFrame;
        if (gObjectOb261EffectScale > 0xC80000) {
            for (slot = orbiting_effect_particle_objects(); slot != orbiting_effect_particle_objects() + 6; ++slot)
                (*slot)->gob_currentFrameIndex = 0;
            gObjectOb261EffectScale = 0x180000;
            gObject258EffectDrawState = 0;
            orbiting_effect_secondary_object()->gob_work3 = 201;
        }
    }
    rotationEnabled = gObject258EffectPhase;
    angleStep = (gObject258EffectElapsedTime * 3 / 2) >> 16;
    angleDirectionStep = gObject258EffectElapsedTime < 0 ? -4 : 4;
    i = 0;
    do {
        GXObject *object = orbiting_effect_particle_objects()[i];
        object->gob_xold = object->gob_xpos;
        object->gob_yold = object->gob_ypos;
        object->gob_oldFlags = object->gob_flags;
        object->gob_oldGroup = object->gob_currentFrameGroup;
        object->gob_oldIndex = object->gob_currentFrameIndex;
        object->gob_leftEdge = object->gob_rightEdge = object->gob_topEdge = object->gob_bottomEdge = 0;
        cur = object->gob_flags2;
        cur ^= (cur * 2 ^ cur) & 0x200;
        object->gob_flags2 = cur & 0xFFFFFEFFu;
        previousAngle = object->gob_work1;
        object->gob_work2 = previousAngle;
        if (rotationEnabled) {
            object->gob_work1 += angleStep + angleDirectionStep;
            if (i == 0 && !(gGameFrameCounter & 15))
                SND_PlaySoundNoPosition(0x113, 0xC0);
        }
        cur = static_cast<unsigned>(object->gob_work1) & 255;
        object->gob_work1 = static_cast<int>(cur);
        previousAngle = object->gob_work2;
#define F(n, q, f)                                                                                                     \
    relatedObject = orbiting_effect_particle_objects()[(i + n) % 6];                                                   \
    if (relatedObject && q)                                                                                            \
    f(relatedObject, q)
        if (previousAngle > 200 && cur < 50) {
            F(1, camera_scroll_effect_object(), GOB_PutObjectInfrontOfObject);
            F(2, camera_scroll_effect_object(), GOB_PutObjectInfrontOfObject);
            F(0, camera_scroll_effect_object(), GOB_PutObjectInfrontOfObject);
            F(4, orbiting_effect_secondary_object(), GOB_PutObjectBehindObject);
            F(3, orbiting_effect_secondary_object(), GOB_PutObjectBehindObject);
            F(5, orbiting_effect_secondary_object(), GOB_PutObjectBehindObject);
        } else if (previousAngle < 50 && cur > 200) {
            F(2, camera_scroll_effect_object(), GOB_PutObjectInfrontOfObject);
            F(1, camera_scroll_effect_object(), GOB_PutObjectInfrontOfObject);
            F(3, camera_scroll_effect_object(), GOB_PutObjectInfrontOfObject);
            F(5, orbiting_effect_secondary_object(), GOB_PutObjectBehindObject);
            F(4, orbiting_effect_secondary_object(), GOB_PutObjectBehindObject);
            F(0, orbiting_effect_secondary_object(), GOB_PutObjectBehindObject);
        } else if (previousAngle < 128 && cur >= 128) {
            F(4, camera_scroll_effect_object(), GOB_PutObjectInfrontOfObject);
            F(3, camera_scroll_effect_object(), GOB_PutObjectInfrontOfObject);
            F(5, camera_scroll_effect_object(), GOB_PutObjectInfrontOfObject);
            F(1, orbiting_effect_secondary_object(), GOB_PutObjectBehindObject);
            F(2, orbiting_effect_secondary_object(), GOB_PutObjectBehindObject);
            F(0, orbiting_effect_secondary_object(), GOB_PutObjectBehindObject);
        } else if (previousAngle >= 128 && cur < 128) {
            F(5, camera_scroll_effect_object(), GOB_PutObjectInfrontOfObject);
            F(4, camera_scroll_effect_object(), GOB_PutObjectInfrontOfObject);
            F(0, camera_scroll_effect_object(), GOB_PutObjectInfrontOfObject);
            F(2, orbiting_effect_secondary_object(), GOB_PutObjectBehindObject);
            F(1, orbiting_effect_secondary_object(), GOB_PutObjectBehindObject);
            F(3, orbiting_effect_secondary_object(), GOB_PutObjectBehindObject);
        }
#undef F
        if (gObject258EffectVariant) {
            j = object->gob_work1;
            if ((j >= 64 && j < 100 && object->gob_work2 < 64) ||
                (j < 64 && object->gob_work2 >= 64 && object->gob_work2 < 100)) {
                gObject258EffectVariant = 0;
                for (slot = orbiting_effect_particle_objects(); slot != orbiting_effect_particle_objects() + 6;
                     ++slot) {
                    (*slot)->gob_work1 -= j - 64;
                    if ((*slot)->gob_work1 >= 0 && (*slot)->gob_work1 < 128)
                        GOB_SetObjectDisplayPriority(*slot, 8);
                }
                gObject261EffectActive = gObject258EffectPhase = gObject258EffectInitialized = 0;
                gObject258EffectDrawState = 1;
                orbiting_effect_secondary_object()->gob_work3 = 200;
                gObject258EffectFrame = -0x30000;
                gObject258EffectLoopState = 0x4000;
            }
        }
        if (object->gob_f114 == -1)
            object->gob_f110 = 0;
        object->gob_f114 = -1;
    } while (++i < 6);
}

// --- orbiting_effect_particles_draw_section ---

#define Q(a)                                                                                                           \
    ((a) > 128 ? -((a) - 128 > 64 ? gex::quarter_sine(256, -(a)) : gex::quarter_sine(-128, (a)))                       \
               : ((a) > 64 ? gex::quarter_sine(128, -(a)) : gex::quarter_sine(0, (a))))
#define orbiting_effect_sine_value(a)                                                                                  \
    ((a) < 0 ? -(-(a) > 256 ? Q((-(a)) % 256) : Q(-(a))) : ((a) > 256 ? Q((a) % 256) : Q(a)))
#define orbiting_effect_cosine_value(a)                                                                                \
    ((a) + 64 < 0                                                                                                      \
         ? -(-((a) + 64) > 256                                                                                         \
                 ? Q((-((a) + 64)) % 256)                                                                              \
                 : (-((a) + 64) > 128                                                                                  \
                        ? -(-((a) + 64) - 128 > 64 ? gex::quarter_sine(320, (a)) : gex::quarter_sine(-192, -(a)))      \
                        : (-((a) + 64) > 64 ? gex::quarter_sine(192, (a)) : gex::quarter_sine(-64, -(a)))))            \
         : ((a) + 64 > 256                                                                                             \
                ? Q(((a) + 64) % 256)                                                                                  \
                : ((a) + 64 > 128                                                                                      \
                       ? -((a) + 64 - 128 > 64 ? gex::quarter_sine(192, -(a)) : gex::quarter_sine(-64, (a)))           \
                       : ((a) + 64 > 64 ? gex::quarter_sine(64, -(a)) : gex::quarter_sine(64, (a))))))
extern "C" void orbiting_effect_particles_draw(GXObject *object) {
    int angle = object->gob_work1;
    int scaleAdjustment = gObject258EffectElapsedTime << 3;
    int scale = gObjectOb261EffectScale + (scaleAdjustment < 0 ? -scaleAdjustment : scaleAdjustment);
    int sa = (orbiting_effect_sine_value(angle) >> 8) * (scale >> 8);
    int sb = (orbiting_effect_cosine_value(angle) >> 8) * (scale >> 8);
    int ca = (orbiting_effect_sine_value(gObjectOb261SwingAngle) >> 8) * (sa >> 8);
    int da = (orbiting_effect_cosine_value(gObjectOb261SwingAngle) >> 8) * (sa >> 8);
    int factor = -(da >> 7) + 0x10000;
    int result = 0x10000000;
    if (factor >= 0x10) {
        factor >>= 4;
        result = 0x10000000 / factor;
    }
    object->gob_xScale = result;
    object->gob_yScale = result;
    object->gob_xpos = orbiting_effect_secondary_object()->gob_xpos + sb;
    object->gob_ypos = orbiting_effect_secondary_object()->gob_ypos + ca + gObject258EffectYPosition;
    int remainingTimer = object->gob_flashTime - 1;
    object->gob_flashTime = remainingTimer;
    if (remainingTimer < 0) {
        GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(object));
        if (angle > 0x10 && angle < 0x70) {
            uint32_t savedColor = object->gob_rect;
            object->gob_rect = 0x1f801c80;
            GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(object));
            object->gob_rect = savedColor;
        }
        return;
    }
    if ((remainingTimer % 2) != 0) {
        GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(object));
        return;
    }
    uint32_t savedColor = object->gob_rect;
    object->gob_rect = 0x1d001d00;
    GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(object));
    object->gob_rect = savedColor;
}

// --- orbiting_effect_particles_init_section ---
extern "C" {

void orbiting_effect_particles_init(GXObject *object) {
    int i;
    GXObject **objectSlot;
    int j;
    GXObject *createdObject;

    if (object->gob_work0 != 0x80)
        return;

    object->gob_currentFrameGroup = 0;
    object->gob_currentFrameIndex = 0;
    object->set_draw_fn(static_cast<GXDrawCallback>(nullptr));
    object->set_clid_fn(static_cast<GXClidCallback>(nullptr));
    i = 0;
    j = 0;
    objectSlot = orbiting_effect_particle_objects();

    do {
        createdObject = GOB_AddObject(0x105, object->gob_xpos, object->gob_ypos, object->load_data());
        if (createdObject != nullptr) {
            createdObject->gob_work0 = i;
            *objectSlot = createdObject;
            createdObject->gob_work1 = j;
            createdObject->gob_work2 = j;
            createdObject->gob_currentFrameGroup = 0;
            createdObject->gob_currentFrameIndex = 0;
            createdObject->set_doit_fn(static_cast<GXDoItCallback>(nullptr));
            if (objectSlot >= orbiting_effect_particle_objects() + 4) {
                if (createdObject != nullptr && orbiting_effect_secondary_object() != nullptr)
                    GOB_PutObjectBehindObject(createdObject, orbiting_effect_secondary_object());
            } else {
                if (createdObject != nullptr && camera_scroll_effect_object() != nullptr)
                    GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(createdObject),
                                                 reinterpret_cast<GXObject *>(camera_scroll_effect_object()));
            }
        }
        j += 0x2b;
        objectSlot++;
        i++;
    } while (objectSlot < orbiting_effect_particle_objects() + 6);

    GOB_SetObjectDisplayPriority(reinterpret_cast<GXObject *>(object), 0);
}
}
