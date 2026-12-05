#include "gex/types.h"
#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/game/level_entry.h"
#include "gex/game/object.h"
#include "gex/engine/audio_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"

namespace {
GXObject **boss_dive_slots() {
    return reinterpret_cast<GXObject **>(&::gBossDiveObjectSlots[0]);
}
} // namespace

// --- turtle_boss_dive_clid_section ---
extern "C" {

int crt_print_formatted_stdout(const char *, ...);
void turtle_boss_dive_clid(GXObject *gob, int *event) {
    int myHitLeft;
    int otherHitLeft;
    if (*event) {
        myHitLeft = gob->hit_box()[0] & 0xffff;
        otherHitLeft = gob->hit_other_box()[0] & 0xffff;
        if ((gob->hit_object()->gob_flags & (s32)0xf00) == 0x200 && !gPlayerCollisionResponsePending &&
            (myHitLeft == otherHitLeft || myHitLeft == 1)) {
            if (gDebugVar > 1)
                crt_print_formatted_stdout(kStrObjectRuntimeDamageGex);
            PlayerDamage();
            return;
        }
        if (otherHitLeft == 1)
            gObject315DiveHitSide = 1;
    }
}
}

// --- turtle_boss_dive_do_it_section ---
extern "C" {
extern int gBossDivePhaseCountdown;

extern int gObject315DiveState;
extern char gBossDiveTargetDebugMessage[], gBossDiveApproachDebugMessage[], gBossDiveRecoveryDebugMessage[];
int crt_print_formatted_stdout(const char *, ...);

void hunt_dive_inner_primary(int *, int *, int *, int *);
int object_315_lookup_heading_for_grid_offset(int, int);
int turtle_boss_lookup_heading_with_quarter_turn(int, int);
int math_rotate_angle_back_three_quarter_turns(int);
void object_315_reset_segment_motion(int, int);
void object_315_reset_heading_and_motion_state(void);
int hunt_dive_inner_secondary(void);
void turtle_boss_dive_do_it(void) {
    int gridCoordinates[4];
    if (gRemoteCollectionTimer == 2) {
        if (!(gObject315DiveFrameCounter % 3))
            gObjectEncounterWaitTimer++;
        if (gObjectEncounterWaitTimer == 0xe)
            gObject315DivePhase = 4;
    }
    gObject315DiveFrameCounter++;
    switch (gObject315DivePhase) {
    case 0:
        if (gDebugVar > 1)
            crt_print_formatted_stdout(gBossDiveTargetDebugMessage);
        hunt_dive_inner_primary(&gridCoordinates[0], &gridCoordinates[1], &gridCoordinates[2], &gridCoordinates[3]);
        if (gridCoordinates[0] == -1)
            break;
        gObject315DiveHeading = object_315_lookup_heading_for_grid_offset(gridCoordinates[0] - gridCoordinates[2],
                                                                          gridCoordinates[1] - gridCoordinates[3]);
        gObject315DiveReturnHeading =
            math_rotate_angle_back_three_quarter_turns(turtle_boss_lookup_heading_with_quarter_turn(
                (gridCoordinates[0] - gridCoordinates[2]) << 16, (gridCoordinates[1] - gridCoordinates[3]) << 16)) >>
            16;
        gObject315DiveOriginX = (gridCoordinates[0] << 21) + 0x340000;
        gObject315DiveOriginY = (gridCoordinates[1] + 1) << 21;
        object_315_reset_segment_motion(gObject315DiveOriginX, gObject315DiveOriginY);
        object_315_reset_heading_and_motion_state();
        gObject315DivePhase = 1;
        return;
    case 1:
        if (gDebugVar > 1)
            crt_print_formatted_stdout(gBossDiveApproachDebugMessage);
        if (hunt_dive_inner_secondary())
            gObject315DivePhase = 2;
        return;
    case 2:
        if (--gBossDivePhaseCountdown >= 0)
            break;
        if (gDebugVar > 1)
            crt_print_formatted_stdout(gBossDiveRecoveryDebugMessage);
        gBossDivePhaseCountdown = 0x1e;
        if (gObject315DiveHitSide) {
            gObject315DivePhase = 2;
            gObject315DiveHitSide = 0;
            return;
        }
        gObject315DivePhase = 0;
        return;
    case 3:
        gridCoordinates[0] = 5;
        gridCoordinates[1] = 0x138;
        gridCoordinates[2] = 8;
        gridCoordinates[3] = 0x135;
        gObject315DiveHeading = object_315_lookup_heading_for_grid_offset(gridCoordinates[0] - gridCoordinates[2],
                                                                          gridCoordinates[1] - gridCoordinates[3]);
        gObject315DiveReturnHeading =
            math_rotate_angle_back_three_quarter_turns(turtle_boss_lookup_heading_with_quarter_turn(
                (gridCoordinates[0] - gridCoordinates[2]) << 16, (gridCoordinates[1] - gridCoordinates[3]) << 16)) >>
            16;
        gObject315DiveOriginX = (gridCoordinates[0] << 21) + 0x340000;
        gObject315DiveOriginY = (gridCoordinates[1] + 1) << 21;
        object_315_reset_segment_motion(gObject315DiveOriginX, gObject315DiveOriginY);
        object_315_reset_heading_and_motion_state();
        gObject315DivePhase = 1;
        return;
    case 4:
        gridCoordinates[1] = 0xcb;
        gridCoordinates[3] = 0xcc;
        gObject315DiveHeading = 0xea00000;
        gridCoordinates[0] = 4;
        gridCoordinates[2] = 4;
        gObject315DiveReturnHeading = 0;
        gObject315DiveOriginX = (gridCoordinates[0] << 21) + 0x340000;
        gObject315DiveOriginY = (gridCoordinates[1] + 1) << 21;
        object_315_reset_segment_motion(gObject315DiveOriginX, gObject315DiveOriginY);
        object_315_reset_heading_and_motion_state();
        gObject307DiveAcceleration = 0xa200;
        gObject315DivePhase = 5;
        return;
    case 5:
        if (hunt_dive_inner_secondary()) {
            gObject315DiveState = 0xb4;
            gObject315DivePhase = 6;
            SND_PlaySoundNoPosition(0x144, 0xff);
        }
        return;
    case 6:
        gCameraYPosition = 0x26d00000;
        if (--gObject315DiveState >= 0)
            break;
        gObject315DivePhase = 7;
        gGameLevelFlowState = 5;
        gLevelTransitionRequested = 3;
        gLevelEntryMetadataTable[0x44].info |= 0x200;
        gLevelRemoteCollectionFlags[gCurrentLevelIndex] |= 2;
        gCurrentLevelIndex = 0x33;
        break;
    }
}
}

// --- turtle_boss_dive_draw_section ---
extern "C" {

extern "C" void turtle_boss_dive_draw(GXObject *object) {
    int segmentIndex = object->gob_work1;
    if (segmentIndex == 1 || segmentIndex == 3 || segmentIndex == 4 || segmentIndex == 5 || segmentIndex == 6) {
        object->gob_angle = 0;
    }
    GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(object));
}
}

// --- turtle_boss_dive_init_section ---
extern "C" {

void object_315_reset_segment_motion(int, int);
void object_315_draw_attached_segments(GXObject *);
void object_315_tick_voice_and_lock_camera_x(GXObject *);
}
extern "C" void turtle_boss_dive_init(GXObject *gob) {
    GXObject **slot;
    int index;
    GXObject *object;
    if (gob->gob_work5 == 3) {
        gObject315DiveFrameCounter = 0;
        gob->set_draw_fn(static_cast<GXDrawCallback>(nullptr));
        gob->set_clid_fn(static_cast<GXClidCallback>(nullptr));
        gob->gob_removeRadius = 0x30000000;
        index = 0;
        slot = boss_dive_slots();
        do {
            object = GOB_AddObject(0x13b, gob->gob_xpos, gob->gob_ypos, gob->load_data());
            if (object != 0) {
                *slot = object;
                object->gob_work1 = index;
                switch (index) {
                case 0:
                    gObject315Head = object;
                    GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(object),
                                                 reinterpret_cast<GXObject *>(gPlayerObject));
                    object->gob_currentFrameGroup = 4;
                    break;
                case 1:
                    object->gob_currentFrameGroup = 2;
                    break;
                case 2:
                    object->gob_currentFrameGroup = 6;
                    break;
                case 3:
                case 4:
                    object->gob_currentFrameGroup = 1;
                    break;
                case 5:
                case 6:
                    object->gob_currentFrameGroup = 0;
                    break;
                case 7:
                    object->gob_currentFrameGroup = 5;
                    break;
                }
                object->gob_currentFrameIndex = 0;
                object->set_doit_fn(static_cast<GXDoItCallback>(nullptr));
                if (slot > boss_dive_slots())
                    GOB_PutObjectBehindObject(object, slot[-1]);
            }
            ++slot;
            ++index;
        } while (slot < boss_dive_slots() + 8);
        object_315_reset_segment_motion(gob->gob_xpos, gob->gob_ypos);
        gObject315DivePhase = 3;
        object = GOB_AddObject(0x13b, gob->gob_xpos, gob->gob_ypos, gob->load_data());
        if (object != 0) {
            GOB_PutObjectBehindObject(object, gPlayerObject);
            object->gob_removeRadius = 0x30000000;
            object->set_doit_fn(static_cast<GXDoItCallback>(nullptr));
            object->set_clid_fn(static_cast<GXClidCallback>(nullptr));
            object->set_draw_fn(object_315_draw_attached_segments);
            object->gob_rect = 0x82000081U;
            object->gob_flags2 |= 0x01000000U;
        }
        object = GOB_AddObject(0x13b, gob->gob_xpos, gob->gob_ypos, gob->load_data());
        if (object != 0) {
            GOB_SetObjectDisplayPriority(reinterpret_cast<GXObject *>(object), 9);
            object->gob_removeRadius = 0x30000000;
            object->set_doit_fn(object_315_tick_voice_and_lock_camera_x);
            object->set_clid_fn(static_cast<GXClidCallback>(nullptr));
            object->set_draw_fn(static_cast<GXDrawCallback>(nullptr));
        }
    }
}
