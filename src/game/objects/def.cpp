#include "gex/game/globals.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/engine/glob_scripts.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"

// --- def_do_it ---
extern "C" void DefDoIt(GXObject *object) {
    unsigned int flags = object->gob_flags2;
    if ((flags & 0x100000) == 0) {
        object->gob_xold = object->gob_xpos;
        object->gob_yold = object->gob_ypos;
        object->gob_oldFlags = object->gob_flags;
        object->gob_oldGroup = object->gob_currentFrameGroup;
        object->gob_oldIndex = object->gob_currentFrameIndex;
        object->gob_leftEdge = 0;
        object->gob_rightEdge = 0;
        object->gob_topEdge = 0;
        object->gob_bottomEdge = 0;
        unsigned int newFlags = ((flags * 2 ^ flags) & 0x200) ^ flags;
        object->gob_flags2 = newFlags;
        object->gob_flags2 = newFlags & 0xfffffeff;
        GOB_ProcessEvents(object);
        if (object->gob_f114 == -1)
            object->gob_f110 = 0;
        object->gob_f114 = -1;
    }
}

// --- def_hit ---
extern "C" {
void *SCRIPT_DoEvent(GXObject *, EncounterScript *, void *, int);

extern EncounterScript gEncounterScriptEventState;
}
extern "C" void DefHit(GXObject *gob, int *hit) {
    unsigned int attackType, defendType, otherCategory, objectCategory;
    int i;
    GXObjectEvent *event;
    if (*hit == 0)
        return;
    if (gob->gob_flashTime > 0)
        return;
    attackType = *gob->hit_box() & 0xffff;
    defendType = *gob->hit_other_box() & 0xffff;
    otherCategory = (gob->hit_object()->gob_flags & 0xf00) >> 8;
    if (attackType == 5)
        return;
    if (gob->hit_object()->gob_type == 1 && !(gob->gob_flags2 & 4) && otherCategory == 2 &&
        !gPlayerCollisionResponsePending &&
        (defendType == attackType || attackType == 1 || attackType == 7 || defendType == 2 || defendType == 6 ||
         (defendType == 0 && attackType == 8) || (defendType == 8 && attackType == 0))) {
        if (gDebugVar > 1)
            TracePrintf_Debug(reinterpret_cast<const char *>(kStrObjectRuntimeDamageGex));
        PlayerDamage();
        event = gob->gob_events;
        i = 12;
        do {
            if (event->eventNumber == 0xd)
                SCRIPT_DoEvent(gob, &gEncounterScriptEventState, event->callback(), event->eventNumber);
            event++;
        } while (--i);
        return;
    }
    if ((((gPlayerCollisionResponsePending && otherCategory == 2) ||
          ((attackType == 2 || (int)attackType == 6 || defendType == 1 || defendType == 7) && otherCategory == 2)) &&
         defendType != 3) ||
        otherCategory == 5) {
        gObjectCurrentCollisionHitArea = hit;
        {
            event = gob->gob_events;
            i = 12;
            do {
                int n = event->eventNumber;
                if (n == 1 ||
                    (((otherCategory == 2 && defendType == 1) || gPlayerCollisionResponsePending) && n == 0x12))
                    SCRIPT_DoEvent(gob, &gEncounterScriptEventState, event->callback(), n);
                event++;
            } while (--i);
        }
        gObjectCurrentCollisionHitArea = 0;
        return;
    }
    objectCategory = gob->gob_flags & 0xf00;
    if (objectCategory == 0xb00 && otherCategory == 3) {
        event = gob->gob_events;
        i = 12;
        do {
            if (event->eventNumber == 0x10)
                SCRIPT_DoEvent(gob, &gEncounterScriptEventState, event->callback(), event->eventNumber);
            event++;
        } while (--i);
    } else if (objectCategory == 0x500) {
        event = gob->gob_events;
        i = 12;
        do {
            if (event->eventNumber == 0x13)
                SCRIPT_DoEvent(gob, &gEncounterScriptEventState, event->callback(), event->eventNumber);
            event++;
        } while (--i);
    }
}

// --- def_init ---
extern "C" void *SCRIPT_DoEvent(GXObject *obj, EncounterScript *script, void *eventToCall, int eventNumber);
extern "C" EncounterScript GXAniScript;

extern "C" void DefInit(GXObject *object, int initializeScripts) {
    if (initializeScripts != 0) {
        for (int i = 0; i < 12; ++i) {
            int eventNumber = object->gob_events[i].eventNumber;
            if (eventNumber == 0x1a) {
                SCRIPT_DoEvent(object, &GXAniScript, object->gob_events[i].callback(), eventNumber);
            }
        }
        return;
    }

    {
        auto *scripts = gex::first_glob_script_set(object->load_data());
        if (auto *first = gex::glob_script_target(scripts, 0)) {
            object->set_script_ptr(0, first);
            if (auto *second = gex::glob_script_target(scripts, 1))
                object->set_script_ptr(1, second);
        }
    }
    object->gob_oldContourDist = 0x100;
}
