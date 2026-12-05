#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/engine/audio_api.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/engine/spatial_sound.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
#include "gex/engine/script_api.h"

// --- swallowable_object_clid_section ---
extern "C" {
extern void player_handle_swallowed_object(GXObject *object);

void swallowable_object_clid(GXObject *object, int *event) {
    int swallowedFrameGroup;
    int32_t savedObjectType;
    int collisionType;

    if (*event != 0) {
        collisionType = object->hit_other_box()[0] & 0xffff;
        if (object->gob_state == 0 && collisionType == 1) {
            object->gob_state = 1;
            swallowedFrameGroup = *((int *)&gObjectFramecount + object->gob_work0);
            object->gob_currentFrameIndex = 0;
            object->gob_currentFrameGroup = swallowedFrameGroup + 0xb;
            object->gob_work1 = 0;
            snd_play_object_sound_default(reinterpret_cast<void **>(object), 0x90);
            savedObjectType = object->gob_type;
            object->gob_type = 0x130;
            player_handle_swallowed_object(object);
            object->gob_type = savedObjectType;
        }
    }
}
}

// --- swallowable_object_draw_section ---
extern "C" {
extern "C" void object_2_draw_layered_animation(GXObject *);

extern "C" {
extern int gSwallowedObjectRotationStep;
}

extern "C" void swallowable_object_draw(GXObject *object) {
    int state = object->gob_state;
    switch (state) {
    case 0:
        object_2_draw_layered_animation(object);
        object->gob_currentFrameIndex = object->gob_work0;
        object->gob_currentFrameGroup = 0;
        if ((object->gob_work7 & 1) != 0) {
            int rotationAngle = object->gob_work4 + gSwallowedObjectRotationStep;
            object->gob_work4 = static_cast<int32_t>(rotationAngle);
            rotationAngle &= 0xff0000;
            object->gob_work4 = static_cast<int32_t>(rotationAngle);
            object->gob_angle = static_cast<int32_t>(rotationAngle);
            GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(object));
            object->gob_angle = 0;
            return;
        }
        GOB_DisplayObject(reinterpret_cast<GXObject *>(object));
        return;
    case 1:
        GOB_DisplayObject(reinterpret_cast<GXObject *>(object));
        return;
    }
}
}

// --- swallowable_object_init_section ---
extern "C" {
extern int gSwallowedObjectGravity;
extern int gSwallowedObjectTerminalVelocity;

extern int gSwallowedObjectCameraRelativeMode;

void swallowable_object_init(GXObject *gob) {
    if (gob->gob_work7 & 3) {
        gob->gob_yAccl = gSwallowedObjectGravity;
        gob->gob_maxyVel = gSwallowedObjectTerminalVelocity;
    }
    gob->set_load_data(gScriptCurrentGlob);
    if (gSwallowedObjectCameraRelativeMode) {
        gob->gob_work5 = gob->gob_xpos - gCameraXPosition;
        gob->gob_work6 = gob->gob_ypos - gCameraYPosition;
    }
    switch (gob->gob_work0) {
    case 1:
        if (UTL_ReallyRandom32() & 1)
            VSIT_PlayVoiceSituation(0x4b);
        else
            VSIT_PlayVoiceSituation(0x5c);
        break;
    case 2:
        if (UTL_ReallyRandom32() & 1)
            VSIT_PlayVoiceSituation(0x5d);
        else
            VSIT_PlayVoiceSituation(0x4c);
        break;
    case 4:
        VSIT_PlayVoiceSituation(0x4e);
        break;
    case 6:
        VSIT_PlayVoiceSituation(0x52);
        break;
    case 3:
    case 5:
    case 7:
    case 8:
    case 9:
    case 10:
        break;
    }
    if (gPlayerHitPointCount < gPlayerMaxHitPoints)
        VSIT_PlayVoiceSituation(0x45);
}
}

#include "gex/game/gob.h"
#include "gex/game/object.h"
#include "gex/engine/script_api.h"
extern "C" {

extern int gSwallowedObjectCapturePending;
extern int gSwallowedObjectCameraRelativeMode;
extern int gSwallowedObjectAnimationPhaseStep;
extern int gSwallowedObjectCapturedAnimationStep;
extern int gSwallowedObjectGroundProbeOffset;
extern int gSwallowedObjectBounceStartVelocity;
extern int gSwallowedObjectBounceMaxVelocity;

void voice_play_if_object_faces_nearby_player(GXObject *gob, int type);
int GOB_LandedOnContours(GXObject *gob, int offset);
int GOB_LandedOnContoursWithOffset(void *level, GXObject *gob);
void swallowable_object_do_it(GXObject *gob) {
    int newVerticalVelocity;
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
        switch (gob->gob_state) {
        case 0:
            if (gSwallowedObjectCapturePending) {
                gob->gob_state = 1;
                gob->gob_currentFrameGroup = gObjectFramecount[gob->gob_work0] + 0xb;
                gob->gob_currentFrameIndex = 0;
                gob->gob_work1 = 0;
                return;
            }
            if (gSwallowedObjectCameraRelativeMode) {
                gob->gob_xpos = gob->gob_work5 + gCameraXPosition;
                gob->gob_ypos = gob->gob_work6 + gCameraYPosition;
            }
            voice_play_if_object_faces_nearby_player(gob, 0x45);
            gob->set_load_data(gScriptCurrentGlob);
            if ((gob->gob_work1 += gSwallowedObjectAnimationPhaseStep) > 0x10000) {
                gob->gob_work1 -= 0x10000;
                gob->gob_work2++;
            }
            if (gob->gob_work7 & 2) {
                GOB_PhysicsStepX(gob);
                GOB_PhysicsStepY(gob);
                if (GOB_LandedOnContours(gob, gSwallowedObjectGroundProbeOffset)) {
                    newVerticalVelocity = gSwallowedObjectBounceStartVelocity - gob->gob_yVel;
                    gob->gob_yVel = newVerticalVelocity < gSwallowedObjectBounceMaxVelocity
                                        ? newVerticalVelocity
                                        : gSwallowedObjectBounceMaxVelocity;
                    GOB_LandedOnContoursWithOffset(gBlockAnims, gob);
                    gob->gob_ypos -= gSwallowedObjectGroundProbeOffset;
                }
            }
            gob->gob_currentFrameGroup = 0;
            gob->gob_currentFrameIndex = gob->gob_work0;
            break;
        case 1:
            if ((gob->gob_work1 += gSwallowedObjectCapturedAnimationStep) > 0x10000) {
                gob->gob_work1 -= 0x10000;
                if (gob->gob_currentFrameIndex == 4)
                    GOB_Remove(reinterpret_cast<GXObject *>(gob));
                else
                    gob->gob_currentFrameIndex++;
            }
            break;
        }
    }
    if (gob->gob_f114 == -1)
        gob->gob_f110 = 0;
    gob->gob_f114 = -1;
}
}