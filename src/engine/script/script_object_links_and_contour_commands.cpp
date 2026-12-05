#include "gex/engine/audio_api.h"
#include "gex/engine/level_api.h"
#include "gex/engine/script_api.h"
#include "gex/engine/globals.h"
#include "gex/engine/debug.h"
#include "gex/engine/script_native.h"
#include "gex/game/object.h"
#include "gex/game/map_groups.h"
#include "gex/game/globals.h"
#include "gex/game/object_api.h"

// --- script_set_load_object ---
extern "C" {
unsigned char *SCRIPT_SetLoadObject(unsigned char *script, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    object->set_load_data(gScriptWorkRegister ? static_cast<void *>(gScriptWorkLoadData) : nullptr);
    return script;
}
}

// --- script_snap_to_contour ---

extern "C" unsigned char *SCRIPT_SnapToContour(unsigned char *value, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    int hotspotX;
    int hotspotY;

    if (GOB_GetHotSpot(object, 0, 0, &hotspotX, &hotspotY) != 0) {
        object->gob_xpos += hotspotX;
        object->gob_ypos += hotspotY;

        int glue = GetGlueDist(gBlockAnims, object);
        if (glue > -0x200000 && glue < 0x200000) {
            object->gob_ypos += glue;
        }

        object->gob_xpos -= hotspotX;
        object->gob_oldContourDist = 0x7fff0000;
        object->gob_ypos -= hotspotY;
    }
    return value;
}

// --- script_unforce_voice_situation ---
extern "C" unsigned char *SCRIPT_UnforceVoiceSituation(unsigned char *script, void *script_object) {
    VSIT_UnforceVoiceSituation();
    return script;
}

// --- script_unlink_object ---
extern "C" {

extern char gScriptContourLinkDebugMessage[];
extern "C" unsigned char *SCRIPT_UnlinkObject(unsigned char *script, void *script_object) {
    auto *gob = static_cast<GXObject *>(script_object);
    GXObject *o;
    int x;
    int y;
    if (gob->parent()) {
        x = 0;
        y = 0;
        o = gob->parent()->child();
        if (gDebugVar > 1)
            TracePrintf_Debug(gScriptContourLinkDebugMessage);
        if (o == gob)
            gob->parent()->set_child(gob->sibling());
        else {
            while (o->sibling() != gob)
                o = o->sibling();
            o->set_sibling(gob->sibling());
        }
        o = gob->parent();
        if (o->parent()) {
            do {
                x += o->gob_xpos;
                y += o->gob_ypos;
                o = o->parent();
            } while (o->parent());
        }
        gob->gob_xpos += o->gob_xpos + x;
        gob->gob_ypos += o->gob_ypos + y;
        gob->set_parent(nullptr);
    }
    return script;
}
}

// --- script_whack_whack ---
extern "C" {

struct GXObject;
struct AngleBoxPair;
void effect_spawn_tail_whack_impact_at_contact(GXObject *, AngleBoxPair *);

extern "C" unsigned char *SCRIPT_WhackWhack(unsigned char *value, void *script_object) {
    auto *object = static_cast<void **>(script_object);
    effect_spawn_tail_whack_impact_at_contact(reinterpret_cast<GXObject *>(object),
                                              reinterpret_cast<AngleBoxPair *>(gObjectCurrentCollisionHitArea));
    return value;
}
}
