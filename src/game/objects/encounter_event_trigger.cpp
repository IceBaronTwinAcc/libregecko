#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/game/object.h"
#include "gex/engine/glob_scripts.h"
#include "gex/engine/render_api.h"
#include "gex/game/object_api.h"

// --- encounter_event_trigger_clid_section ---
extern "C" {

void encounter_event_trigger_clid(GXObject *gob, int *hitFlag) {
    int i;
    unsigned int contactKind, otherObjectCategory;
    if (*hitFlag && gob->gob_work0 == 0x80) {
        contactKind = *gob->hit_other_box() & 0xffff;
        otherObjectCategory = (gob->hit_object()->gob_flags >> 8) & 0xf;
        if (otherObjectCategory == 2 && contactKind == 1 && gob->gob_work0 == 0x80 && gob->gob_work2 < 0) {
            gObject234HitFlashPending = 1;
            i = 20;
            do {
                effect_spawn_particle_for_object_229_or_234(gob, 0);
            } while (--i);
            RezOutObject(gob);
            gob->gob_work2 = 20;
        }
    }
}
}

// --- encounter_event_trigger_do_it_section ---
extern "C" {
extern int gObject234UpdateTicks;
extern int gObject234VerticalBobOffsets[];

void bobbing_scene_decoration_do_it(GXObject *);

void encounter_event_trigger_do_it(GXObject *gob) {
    GXObject *spawnedCopy;
    if (gob->gob_work0 == 0x400) {
        gObject234UpdateTicks++;
        DefDoIt(gob);
        if (gob->gob_work1 == 1)
            gObjectEncounterFocusTarget = 0;
        if (!(gObject234UpdateTicks % 8)) {
            effect_spawn_particle_for_object_229_or_234(gob, 1);
            return;
        }
    } else if (gob->gob_work0 != 0x80) {
        bobbing_scene_decoration_do_it(gob);
        if (gObject234HitFlashPending) {
            gObject234HitFlashPending = 0;
            gob->gob_currentFrameGroup = 1;
            gob->gob_currentFrameIndex = 0;
            return;
        }
    } else {
        if (!--gob->gob_work2)
            gob->gob_currentFrameIndex = 1;
        if (--gob->gob_work6 <= 0) {
            gob->gob_work6 = 3;
            if (++gob->gob_work5 == 10)
                gob->gob_work5 = 0;
            gob->gob_ypos += gObject234VerticalBobOffsets[gob->gob_work5] << 16;
        }
        if ((gObjectEventTriggeredState && !gob->gob_work1 && gObjectScriptCompletionState) ||
            (gObjectEventSecondaryState && gob->gob_work1 == 2 && gObjectScriptRunningState)) {
            spawnedCopy = GOB_AddObject(0xea, gob->gob_xpos, gob->gob_ypos, gob->load_data());
            if (spawnedCopy) {
                spawnedCopy->gob_currentFrameGroup = 2;
                spawnedCopy->gob_currentFrameIndex = 0;
                spawnedCopy->gob_flags = gob->gob_flags;
                spawnedCopy->gob_flags |= 0x200000;
                GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(spawnedCopy),
                                             reinterpret_cast<GXObject *>(gob));
            }
            gob->gob_currentFrameIndex = 0;
            RezInObject(gob);
            if (gObjectEventSecondaryState) {
                gObjectScriptCompletionState = 1;
                gObjectScriptRunningState = 0;
            } else {
                gObjectScriptRunningState = 1;
                gObjectScriptCompletionState = 0;
            }
            gObjectEventSecondaryState = 0;
            gObjectEventTriggeredState = 0;
        }
    }
}
}

// --- encounter_event_trigger_init_section ---
extern "C" {

extern "C" void encounter_event_trigger_init(GXObject *gob) {

    if (gob->gob_work0 == 0x400) {
        DefInit(reinterpret_cast<GXObject *>(gob), 0);
        if (auto *scripts = gex::first_glob_script_set(gob->load_data())) {
            gObjectOb229ItPointer = gex::glob_script_target(scripts, 1);
            for (unsigned i = 0; i < encounter_primary_scripts; ++i) {
                if (auto *target = gex::glob_script_target(scripts, 2 + i))
                    encounter_scripts[i].script = target;
            }
        }
        gObjectEncounterFocusTarget = static_cast<GXObject *>(gob);
        gob->gob_flags2 |= 0x40u;
        gObject234HitFlashPending = 0;
        return;
    }
    if (gob->gob_work0 == 0x80) {
        gob->gob_currentFrameGroup = 0;
        gob->gob_currentFrameIndex = 1;
        gob->gob_flags2 |= 0x10u;
    }
}
}
