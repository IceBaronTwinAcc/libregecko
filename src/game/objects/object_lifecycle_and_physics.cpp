#include "gex/game/globals.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/engine/glob_runtime.h"
#include "gex/engine/archive_api.h"
#include "gex/engine/native_lists.h"
#include "gex/game/collision.h"
#include "gex/game/collision_api.h"
#include "gex/game/gob.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
#include "gex/engine/script_api.h"
#include "gex/game/player_api.h"
#include "gex/engine/palette_source.h"
#include "gex/engine/archive_file.h"

#include "gex/engine/script_api.h"

// --- gob_init_objects ---
extern "C" {

void GOB_InitObjects(void) {
    GXObject *object;
    int n;
    ObjectList *list;
    LST_Init(&free_object_list_head);
    object = static_cast<GXObject *>(MEM_AllocMem(100 * static_cast<int>(sizeof(GXObject))));
    GOB_ObjectsMem = object;
    n = 100;
    do {
        LST_AddTail(&free_object_list_head, object);
        object++;
    } while (--n);
    list = gLevelObjectLists;
    do {
        LST_Init(list);
        list++;
    } while (list != gLevelObjectLists + 10);
}
}

// --- gob_keep_left ---
extern "C" {
extern "C" void GOB_KeepLeft(GXObject *gob, AngleEdges *edges) {
    uint32_t val = (static_cast<uint32_t>(edges->right) & 0x1fffffu) + 0x10000u;
    gob->gob_xpos = static_cast<int32_t>(static_cast<uint32_t>(gob->gob_xpos) - val);
}
}

// --- gob_keep_right ---
extern "C" {
extern "C" void GOB_KeepRight(GXObject *gob, AngleEdges *edges) {
    gob->gob_xpos = static_cast<int32_t>(static_cast<uint32_t>(gob->gob_xpos) +
                                         (0x200000u - (static_cast<uint32_t>(edges->left) & 0x1fffffu)));
}
}

// --- gob_landed_on_contours ---
extern "C" {
extern int gObjectLifecyclePhysicsStepEnabled;
// VC4 orders commutative operands/registers by internal symbol numbering,

extern char kStrObjectLifecyclePhysicsLandeddistLdOldLd[];

int GOB_LandedOnContours(GXObject *gob, int offset) {
    int dist;
    gob->gob_ypos += offset;
    dist = GetGlueDist(gBlockAnims, gob);
    gob->gob_ypos -= offset;
    if (gDebugVar > 2 && gPlayerObject == gob)
        TracePrintf_Debug(reinterpret_cast<const char *>(kStrObjectLifecyclePhysicsLandeddistLdOldLd), dist >> 16,
                          gob->gob_oldContourDist >> 16);
    if (dist <= 0x18000 && dist >= gObjectLifecyclePhysicsStepEnabled &&
        (gob->gob_oldContourDist >= -0x20000 || gob->gob_oldContourDist < -0x7e000000)) {
        gob->gob_oldContourDist = 0;
        gob->gob_ypos += dist;
        return 1;
    }
    gob->gob_oldContourDist = dist;
    if (gob->rider() && !gob->gob_f114)
        return 1;
    return 0;
}
}

// --- gob_physics_step_x ---
extern "C" void GOB_PhysicsStepX(GXObject *gob) {
    gob->gob_xVel = gob->gob_xAccl + gob->gob_xVel;
    if (gob->gob_xVel > gob->gob_maxxVel)
        gob->gob_xVel = gob->gob_maxxVel;
    else if (gob->gob_xVel < -gob->gob_maxxVel)
        gob->gob_xVel = -gob->gob_maxxVel;
    gob->gob_xpos += gob->gob_xVel;
}

// --- gob_physics_step_y ---
extern "C" void GOB_PhysicsStepY(GXObject *gob) {
    int maxVel;
    int vel = gob->gob_yVel + gob->gob_yAccl;
    maxVel = gob->gob_maxyVel;
    gob->gob_yVel = vel;
    if (maxVel < vel) {
        gob->gob_yVel = maxVel;
    } else if (vel < -maxVel) {
        gob->gob_yVel = -maxVel;
    }
    gob->gob_ypos += gob->gob_yVel;
}

// --- gob_process_events ---
typedef int (*EventHandler)(GXObject *);

extern "C" EncounterScript gEncounterScriptHitEventState;
extern "C" void GOB_ProcessXPositionChange(GXObject *);
extern "C" void GOB_ProcessYPositionChange(GXObject *);
extern "C" void *SCRIPT_DoEvent(GXObject *, EncounterScript *, void *, int);
extern "C" void GOB_ProcessEvents(GXObject *object) {
    if (object->parent() == nullptr && OBI_CheckRemoveObject(reinterpret_cast<GXObject *>(object)) != 0)
        return;
    object->gob_flags &= 0xe0ffffffu;
    if (object->gob_flags & 0x4000)
        GOB_ProcessXPositionChange(object);
    if (object->gob_flags & 0x8000)
        GOB_ProcessYPositionChange(object);
    if (object->script_ptr(0) != nullptr) {
        object->set_script_ptr(0, SCRIPT_DoEvent(object, &object->gob_scripts[0], object->script_ptr(0), 0));
    }
    if (object->script_ptr(1) != nullptr) {
        object->set_script_ptr(1, SCRIPT_DoEvent(object, &object->gob_scripts[1], object->script_ptr(1), -1));
    }
    GXObjectEvent *event = object->gob_events;
    int count = 12;
    do {
        int eventNumber = event->eventNumber;
        if (eventNumber != 0) {
            if (gex::script_event_handler(eventNumber)(object) != 0) {
                SCRIPT_DoEvent(object, &gEncounterScriptHitEventState, event->callback(), eventNumber);
            }
        }
        event++;
        count--;
    } while (count != 0);
}

// --- gob_process_x_position_change ---
extern "C" void collision_move_object_x_along_tile_contours(GXObject *, int);
extern "C" void GOB_ProcessXPositionChange(GXObject *gob) {
    int sum = gob->gob_xAccl + gob->gob_xVel;
    int bound = gob->gob_maxxVel;
    gob->gob_xVel = sum;
    if (bound < sum)
        gob->gob_xVel = bound;
    else {
        int lower = -bound;
        if (sum < lower)
            gob->gob_xVel = lower;
    }
    collision_move_object_x_along_tile_contours(gob, gob->gob_xVel);
}

// --- gob_process_y_position_change ---
extern "C" {
extern void guillotine_update_movement(GXObject *, int);
void GOB_ProcessYPositionChange(GXObject *gob) {
    gob->gob_yVel += gob->gob_yAccl;
    if (gob->gob_yVel > gob->gob_maxyVel)
        gob->gob_yVel = gob->gob_maxyVel;
    else if (gob->gob_yVel < -gob->gob_maxyVel)
        gob->gob_yVel = -gob->gob_maxyVel;
    guillotine_update_movement(gob, gob->gob_yVel);
}
}

// --- gob_put_object_behind_object ---

extern "C" void GOB_PutObjectBehindObject(void *object, void *referenceObject) {
    LST_Remove(object);
    LST_InsertBefore(referenceObject, object);
}

// --- gob_put_object_infront_of_object ---

extern "C" void GOB_PutObjectInfrontOfObject(GXObject *object, GXObject *referenceObject) {
    LST_Remove(object);
    LST_InsertAfter(referenceObject, object);
}

// --- gob_remove ---
extern "C" {
void GOB_Remove(GXObject *object) {
    if (object->gob_flags & 0x2000)
        GOB_RemoveMapObject(reinterpret_cast<GXObject *>(object));
    else
        GOB_RemoveObject(object);
}
}

// --- gob_remove_object ---
extern "C" {
// VC4 orders commutative operands/registers by internal symbol numbering,

void GOB_CallInit(GXObject *, int);
}

extern "C" void GOB_RemoveObject(GXObject *gob) {
    do {
        if ((gob->gob_flags & 0x800000) != 0) {
            GOB_CallInit(gob, 1);
        }
        CLD_RemoveObjectCollision(gob);
        if (gob == current_rider_object)
            current_rider_object = 0;
        if (gob == platform_support_object)
            platform_support_object = 0;
        if (gob == gPlayerPlayerSideCrawlPointer)
            gPlayerPlayerSideCrawlPointer = 0;
        if (gob == gPlayerPlayerFaceSupportTransitionsPointerSlot2)
            gPlayerPlayerFaceSupportTransitionsPointerSlot2 = 0;
        if (gob == gPlayerPlayerFaceSupportTransitionsPointer)
            gPlayerPlayerFaceSupportTransitionsPointer = 0;
        if (gob == gPlayerPlayerMotionLevelUpdatesPointer)
            gPlayerPlayerMotionLevelUpdatesPointer = 0;
        gob->gob_flags |= 0x100000;
        if (gob->child() != nullptr) {
            GOB_RemoveObject(gob->child());
        }
        gob = gob->sibling();
    } while (gob != 0);
}

// --- gob_reset_pos ---
extern "C" void object_make_position_relative_to_link(GXObject *object);
extern "C" void GOB_ResetPos(GXObject *object) {
    if (GXObject *child = object->child())
        GOB_ResetPos(child);
    if (GXObject *sibling = object->sibling())
        GOB_ResetPos(sibling);
    object_make_position_relative_to_link(object);
}

// --- gob_reset_state ---
// Partial 32-bit field view; no claim that the full GXObject layout is recovered.

extern "C" const char *kLevelStateNames[];
extern "C" const char kPlayerStateTraceFormat[];

extern "C" void GOB_ResetState(GXObject *object) {
    object->set_load_data(gScriptCurrentGlob);
    object->gob_leftEdge = 0;
    object->gob_rightEdge = 0;
    object->gob_topEdge = 0;
    object->gob_bottomEdge = 0;
    if (gDebugVar > 2)
        TracePrintf_Debug(reinterpret_cast<const char *>(kPlayerStateTraceFormat), kLevelStateNames[object->gob_state]);
}

// --- gob_rezzify_object ---
extern "C" void *GOB_GetCurrentFrameOrReset(GXObject *);

extern "C" void GOB_RezzifyObject(GXObject *object) {
    if (object->gob_currentFrameIndex < 0)
        return;

    GXObFrame *spriteFrame;
    GlobExtra **drawEntryCursor;
    GlobExtra *drawEntry;

    spriteFrame = reinterpret_cast<GXObFrame *>(GOB_GetCurrentFrameOrReset(object));
    if (spriteFrame == nullptr)
        return;

    if (object->plut() != 0) {
        RezzifyPLUT(object->plut(), gex::palette_override_encoding(object->plut()));
        return;
    }

    drawEntryCursor = spriteFrame->extras;
    if (drawEntryCursor == nullptr)
        return;

    while (*drawEntryCursor != nullptr) {
        drawEntry = *drawEntryCursor;
        drawEntryCursor += 1;
        if (static_cast<int32_t>(gex::archive_word(drawEntry->image)) > 0)
            RezzifyPLUT(drawEntry->palette, VramPixelEncoding::little_endian);
    }
}
