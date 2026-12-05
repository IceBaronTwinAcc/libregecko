#include "gex/game/globals.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/engine/audio_api.h"
#include "gex/engine/render_api.h"
#include "gex/game/input_api.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"
#include "gex/engine/script_api.h"

// --- encounter_event_controller_clid_section ---
extern "C" {

int object_229_test_beam_player_contact();
void encounter_event_controller_clid(GXObject *gob, int *hitFlag) {
    unsigned int a;
    unsigned int b;
    unsigned int otherObjectCollisionType;
    if (*hitFlag != 0 && gob->gob_work2 == 0 && gob->gob_work0 == 0x40) {
        a = static_cast<uint32_t>(*gob->hit_box()) & 0xffff;
        b = static_cast<uint32_t>(*gob->hit_other_box()) & 0xffff;
        otherObjectCollisionType = (gob->hit_object()->gob_flags & 0xf00) >> 8;
        if (a == 5) {
            if (object_229_test_beam_player_contact())
                PlayerDamage();
            gBeamSegmentEndY = 0;
            gBeamSegmentEndX = 0;
            gBeamSegmentStartY = 0;
            gBeamSegmentStartX = 0;
            return;
        }
        if (otherObjectCollisionType == 2 && gPlayerCollisionResponsePending == 0 && (b == a || a == 1)) {
            if (gDebugVar > 1)
                TracePrintf_Debug(reinterpret_cast<const char *>(kStrObjectRuntimeDamageGex));
            PlayerDamage();
            return;
        }
        if (otherObjectCollisionType == 5 && gob->gob_flashTime <= 0) {
            gObjectOb229ItPointer = gObjectEncounterBranchTarget;
            return;
        }
    } else if (*hitFlag != 0 && gob->gob_work2 == 0 && (gob->gob_flags >> 8 & 0xf) == 4 &&
               gob->hit_object() == gPlayerObject) {
        PlayerDamage();
    }
}
}

// --- encounter_event_controller_draw_section ---
extern "C" void graphics_drawing_secondary(GXObject *, unsigned int);
extern "C" int gObject229BeamEnabled;
extern "C" void encounter_event_controller_draw(GXObject *gob) {
    unsigned int savedPixelColor;
    int xpos;
    int ypos;
    int xscale;
    int yscale;
    int t;
    xpos = gob->gob_xpos;
    ypos = gob->gob_ypos;
    xscale = gob->gob_xScale;
    yscale = gob->gob_yScale;
    object_apply_depth_scale_and_draw_offset(gob);
    t = gob->gob_flashTime - 1;
    gob->gob_flashTime = t;
    if (t <= 0) {
        GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(gob));
    } else if (t % 2) {
        GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(gob));
    } else {
        savedPixelColor = gob->gob_rect;
        gob->gob_rect = 0x1d001d00;
        GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(gob));
        gob->gob_rect = savedPixelColor;
    }
    gob->gob_xpos = xpos;
    gob->gob_ypos = ypos;
    gob->gob_xScale = xscale;
    gob->gob_yScale = yscale;
    if (gObject229BeamEnabled != 0)
        graphics_drawing_secondary(gob, (unsigned int)gob->gob_work4);
}

#include "gex/game/object.h"
typedef int (*EventHandler)(GXObject *);
extern "C" {
extern int gObject229UpdateTicks;
extern int gEventWaitFrames;
extern int gObjectBehaviorUpdateState;

extern int gObject229BeamEnabled;

extern EncounterScript gEncounterEventScriptState;

void GOB_ProcessXPositionChange(GXObject *);
void GOB_ProcessYPositionChange(GXObject *);
void GFX_Fade(int, int, int, int, int, int, int);
int EVENT_ExtractShort(unsigned char **);
int object_229_step_animation_event_stream(GXObject *, int);
void *SCRIPT_DoEvent(GXObject *, EncounterScript *, void *, int);
void object_229_spawn_spinning_emitter_at_hotspot(GXObject *);
void object_229_spawn_secondary_animation_at_position(GXObject *, int, int);
void object_229_spawn_group_17_animation_at_hotspot(GXObject *);
void encounter_event_controller_do_it(GXObject *gob) {
    int eventOpcode, n, deltaY, i;
    GXObjectEvent *event;
    gObject229UpdateTicks++;
    if (gObject229UpdateTicks % 60 == 0)
        VSIT_PlayVoiceSituation(0x44);
    if (gObject229UpdateTicks % 240 == 0)
        VFX_Play(0x44);
    if (gEventWaitFrames > 0) {
        gEventWaitFrames--;
        return;
    }
    gob->gob_xold = gob->gob_xpos;
    gob->gob_yold = gob->gob_ypos;
    gob->gob_oldFlags = gob->gob_flags;
    gob->gob_oldGroup = gob->gob_currentFrameGroup;
    gob->gob_oldIndex = gob->gob_currentFrameIndex;
    gob->gob_leftEdge = 0;
    gob->gob_rightEdge = 0;
    gob->gob_topEdge = 0;
    gob->gob_bottomEdge = 0;
    gob->gob_flags2 = ((gob->gob_flags2 * 2 ^ gob->gob_flags2) & 0x200) ^ gob->gob_flags2;
    gob->gob_flags2 &= ~0x100;
    if (gObjectEncounterInputLocked) {
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x00] = 0;
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x01] = 0;
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x02] = 0;
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x03] = 0;
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x04] = 0;
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x05] = 0;
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x06] = 0;
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x07] = 0;
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x08] = 0;
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x09] = 0;
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x0a] = 0;
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x0b] = 0;
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x0f] = 0;
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x10] = 0;
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x11] = 0;
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x12] = 0;
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] = 0;
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] = 0;
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] = 0;
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x16] = 0;
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x17] = 0;
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x18] = 0;
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x19] = 0;
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x1a] = 0;
        gInputActionBits = 0;
    }
    eventOpcode = *gObjectOb229ItPointer++;
    gObjectBehaviorUpdateState = gob->gob_work2;
    gob->gob_flags &= 0xe0ffffff;
    GOB_ProcessXPositionChange(gob);
    GOB_ProcessYPositionChange(gob);
    while (eventOpcode > 100) {
        switch (eventOpcode) {
        case 0x65:
            gCameraMinimumDepthScale = 0x10000;
            gCameraMaximumDepthScale = 0x10000;
            gCameraZoomTransitionMode = 0x65;
            break;
        case 0x66:
            gCameraMinimumDepthScale = 0x10000;
            gCameraMaximumDepthScale = 0x10000;
            gCameraZoomTransitionMode = 0x66;
            break;
        case 0x67:
            gCameraMinimumDepthScale = 0x10000;
            gCameraMaximumDepthScale = 0x10000;
            gCameraZoomTransitionMode = 0x67;
            break;
        case 0x68:
            gCameraMinimumDepthScale = 0x10000;
            gCameraMaximumDepthScale = 0x20000;
            gCameraZoomTransitionMode = 0x68;
            break;
        case 0x69:
            gCameraMinimumDepthScale = 0x20000;
            gCameraMaximumDepthScale = 0x20000;
            gCameraZoomTransitionMode = 0x69;
            break;
        case 0x6a:
            gCameraMinimumDepthScale = 0x20000;
            gCameraMaximumDepthScale = 0x20000;
            gCameraZoomTransitionMode = 0x6a;
            break;
        case 0x97:
            if (!gObjectPalWaitFadeStateFlag)
                GFX_Fade(1, 0, 0, 0, 0, 0, 0);
            break;
        case 0x98:
            if (!gObjectPalWaitFadeStateFlag)
                GFX_Fade(0x3c, 0, 0xff, 0, 0xff, 0, 0xff);
            break;
        case 0x99:
            VSIT_ForceVoiceSituation(0x5a);
            gObjectEncounterVoiceLockActive = 1;
            break;
        case 0x9a:
            gObjectEventTriggeredState = 1;
            break;
        case 0x9b:
            gObjectOb229ItPointer += EVENT_ExtractShort(&gObjectOb229ItPointer) - 2;
            break;
        case 0x9c:
            gGameLevelFlowState = -1;
            gLevelFlowControllerState = 5;
            gLevelTransitionRequested = 1;
            break;
        case 0x9d:
            gObjectEncounterInputLocked = 1;
            break;
        case 0x9e:
            VFX_Play(0x5a);
            VSIT_UnforceVoiceSituation();
            gObjectEncounterInputLocked = 0;
            break;
        case 0x9f:
            n = EVENT_ExtractShort(&gObjectOb229ItPointer) << 16;
            deltaY = EVENT_ExtractShort(&gObjectOb229ItPointer) << 16;
            gPlayerObject->gob_xpos += n;
            gPlayerObject->gob_ypos += deltaY;
            break;
        case 0xa0:
            gObjectEventSecondaryState = 1;
            break;
        case 0xa1:
            RezOutObject(gPlayerObject);
            break;
        case 0xa2:
            gEventWaitFrames = *gObjectOb229ItPointer++;
            if (gob->gob_f114 == -1)
                gob->gob_f110 = 0;
            gob->gob_f114 = -1;
            return;
        case 0xa3:
            gob->gob_flashTime = 100000;
            break;
        case 0xc9:
            n = EVENT_ExtractShort(&gObjectOb229ItPointer);
            if ((gPlayerObject->gob_ypos > 0x1a00000 || gPlayerObject->gob_xpos < 0x1600000) &&
                gPlayerObject->gob_xpos < 0x3840000)
                gObjectOb229ItPointer += n - 2;
            break;
        case 0xca:
            n = EVENT_ExtractShort(&gObjectOb229ItPointer);
            if (gPlayerObject->gob_xpos > 0x4b00000)
                gObjectOb229ItPointer += n - 2;
            break;
        case 0xcb:
            gObjectEncounterLoopTarget = gObjectOb229ItPointer;
            gObjectEncounterLoopTarget += EVENT_ExtractShort(&gObjectOb229ItPointer);
            break;
        case 0xcc:
            gObjectEncounterBranchTarget = gObjectOb229ItPointer;
            gObjectEncounterBranchTarget += EVENT_ExtractShort(&gObjectOb229ItPointer);
            break;
        case 0xff:
            gob->gob_flashTime = 0;
            gObjectOb229ItPointer = gObjectEncounterLoopTarget;
            break;
        }
        eventOpcode = *gObjectOb229ItPointer++;
    }
    if (!object_229_step_animation_event_stream(gob, eventOpcode))
        gObjectOb229ItPointer--;
    if (void *scriptSlot = gob->script_ptr(1)) {
        void *result = SCRIPT_DoEvent(gob, &gob->gob_scripts[1], scriptSlot, -1);
        gob->set_script_ptr(1, result);
    }
    if (gObjectEncounterRemoteWaitActive) {
        if (++gRemoteCollectionTimer > 500) {
            gRemoteCollectionTimer = 0;
            gObjectEncounterRemoteWaitActive = 0;
        }
    } else if (gObjectEncounterScriptWaitActive) {
        if (++gObjectEncounterWaitTimer > 500) {
            gObjectEncounterWaitTimer = 0;
            gObjectEncounterScriptWaitActive = 0;
        }
    }
    switch (gob->gob_work1) {
    case 1:
        object_229_spawn_spinning_emitter_at_hotspot(gob);
        break;
    case 2:
        object_229_spawn_secondary_animation_at_position(gob, gob->gob_work4, 0xc80000);
        break;
    case 3:
        object_229_spawn_group_17_animation_at_hotspot(gob);
        break;
    case 4:
        gObjectEncounterEmitterCameraTarget = 0;
        break;
    case 5:
        gRemoteCollectionTimer = 0;
        gObjectEncounterRemoteWaitActive = 1;
        break;
    case 6:
        gObjectEncounterWaitTimer = 0;
        gObjectEncounterScriptWaitActive = 1;
        break;
    case 7:
        gCameraZoomTransitionMode = gob->gob_work4;
        break;
    case 8:
        gCameraMinimumDepthScale = gob->gob_work4;
        break;
    case 9:
        gCameraMaximumDepthScale = gob->gob_work4;
        break;
    case 10:
        gObject229BeamEnabled = 1;
        break;
    case 11:
        gObject229BeamEnabled = 0;
        break;
    }
    if (gob->gob_work1)
        gob->gob_work1 = 0;
    event = gob->gob_events;
    for (i = 0; i < 12; i++) {
        n = event->eventNumber;
        if (n && gex::script_event_handler(n)(gob))
            SCRIPT_DoEvent(gob, &gEncounterEventScriptState, event->callback(), n);
        event++;
    }
    if ((gObjectBehaviorUpdateState <= 0x8000 && gob->gob_work2 > 0x8000) ||
        (gObjectBehaviorUpdateState > 0x10000 && gob->gob_work2 <= 0x10000))
        GOB_SetObjectDisplayPriority(reinterpret_cast<GXObject *>(gob), 2);
    else if (gObjectBehaviorUpdateState > 0 && gob->gob_work2 == 0)
        GOB_SetObjectDisplayPriority(reinterpret_cast<GXObject *>(gob), 3);
    if (gob->gob_f114 == -1)
        gob->gob_f110 = 0;
    gob->gob_f114 = -1;
}
}

#include "gex/game/encounter_scripts.h"
#include "gex/game/object.h"
#include "gex/engine/glob_scripts.h"
#include "gex/engine/script_api.h"
#include "gex/game/level_api.h"
struct LoadData;
extern "C" {

extern int gObjectEncounterInitialWaitFrames;
void GFX_Fade(int mode, int from, int to, int a, int b, int c, int d);
void encounter_event_controller_init(GXObject *gob, int flag) {
    LoadData *data;
    unsigned i;
    unsigned char *value;
    if (gob->gob_work0 == 0x40) {
        if (flag) {
            gObjectEncounterEmitterCameraTarget = nullptr;
            return;
        }
        data = static_cast<LoadData *>(gob->load_data());
        if (auto *scripts = gex::first_glob_script_set(data)) {
            for (i = 0; i < encounter_secondary_scripts; i++) {
                value = gex::glob_script_target(scripts, i);
                if (value)
                    encounter_scripts[encounter_primary_scripts + i].script = value;
            }
        }
        gPlayerObject->gob_flags2 |= 0x40;
        gob->gob_flags2 |= 0x40;
        gCameraLevelIntroEnabled = 0;
        gob->gob_scripts[0] = to_entity_script(encounter_scripts[0]);
        gob->gob_flags |= 0x80000000;
        gObjectEncounterController = gob;
        gObjectEncounterScriptWaitActive = 0;
        gObjectEncounterRemoteWaitActive = 0;
        gObjectEncounterVoiceLockActive = 0;
        gObjectEncounterWaitTimer = 0;
        gRemoteCollectionTimer = 0;
        gObjectEncounterLoopTarget = 0;
        gObjectEncounterBranchTarget = 0;
        gObjectEncounterEmitterCameraTarget = nullptr;
        gObjectEventTriggeredState = 1;
        gObjectScriptCompletionState = 1;
        gObjectEventSecondaryState = 0;
        gObjectScriptRunningState = 0;
        gObjectEncounterInputLocked = 0;
        gCameraZoomTransitionMode = 0;
        gObjectInitializationState = -1;
        gObjectEncounterFocusTarget = 0;
        gLevelOb229StateFlag = 1;
        gCameraMinimumDepthScale = 0x10000;
        gCameraMaximumDepthScale = 0x20000;
        gObjectEncounterInitialWaitFrames = 6;
        if (!gObjectPalWaitFadeStateFlag)
            GFX_Fade(1, 0, 0, 0, 0, 0, 0);
    }
}
}