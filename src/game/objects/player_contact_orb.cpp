#include "gex/game/globals.h"
#include "gex/engine/audio_api.h"
#include "gex/game/object.h"
#include "gex/engine/unaligned.h"
#include "gex/game/gob.h"
#include "gex/game/object_api.h"

// --- player_contact_orb_clid_section ---
extern "C" {

extern int kObject271ContactOffsets[4][2];

void player_contact_orb_clid(GXObject *object, int *collisionEvent) {
    int savedFrameIndex;

    if (*collisionEvent != 0) {
        gPlayerOb271StateFlag = 1;
        gPlayerOb271StateFlagSlot3 = ~static_cast<uint32_t>(object->gob_work1) & 1;
        if ((static_cast<uint32_t>(*object->hit_box()) & 0xffff) == 8) {
            gPlayerPlayerFaceActionsDamageStateFlagSlot2 = 1;
            gObjectOb271Pointer = object->gob_work2;
        }
        savedFrameIndex = object->gob_currentFrameIndex;
        object->gob_currentFrameIndex = 0;
        const int idx = object->gob_work2;
        gObject271ContactXPosition =
            static_cast<int32_t>(gex::load_native_u32(&kObject271ContactOffsets[idx][0])) + object->gob_xpos;
        gPlayerOb271StateFlagSlot2 =
            static_cast<int32_t>(gex::load_native_u32(&kObject271ContactOffsets[idx][1])) + object->gob_ypos;
        object->gob_currentFrameIndex = savedFrameIndex;
    }
}
}

// --- player_contact_orb_do_it_section ---
extern "C" {
extern "C" void player_contact_orb_do_it(void *gob) {
    OBI_CheckRemoveObject(reinterpret_cast<GXObject *>(gob));
}
}

// --- player_contact_orb_draw_section ---
extern "C" {

extern int gDirectionalObjectForwardFrameStep;
extern int gDirectionalObjectReverseFrameStep;

extern "C" void player_contact_orb_draw(GXObject *object) {
    if (object->gob_work1 & 2)
        return;
    if (object->gob_work1 & 1) {
        object->gob_currentFrameIndex += gDirectionalObjectForwardFrameStep;
        if (object->gob_currentFrameIndex > 0x1c) {
            object->gob_currentFrameIndex -= 0x1d;
            GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(object));
            return;
        }
    } else {
        object->gob_currentFrameIndex -= gDirectionalObjectReverseFrameStep;
        if (object->gob_currentFrameIndex < 0) {
            object->gob_currentFrameIndex += 0x1d;
        }
    }
    GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(object));
}
}

// --- player_contact_orb_init_section ---
extern "C" {
extern int gDirectionalObjectAngleByFacing[];

void player_contact_orb_init(GXObject *gob) {
    gob->gob_currentFrameGroup = (gob->gob_work1 & 1) == 0;
    gob->gob_angle = gDirectionalObjectAngleByFacing[((gob->gob_work1 & 1) ? 4 : 0) | gob->gob_work2];
    VSIT_PlayVoiceSituation(0x49);
}
}
