#include "gex/engine/debug.h"
#include "gex/game/globals.h"
#include "gex/game/player_api.h"
#include "gex/game/globals.h"
#include "gex/engine/spatial_sound.h"
#include "gex/game/object.h"
extern "C" {
extern int gPlayerSwallowedObjectHandlingState;

void player_commit_pending_swallow(void);

void player_handle_swallowed_object(GXObject *object) {
    if (current_rider_object != nullptr) {
        assert_fail((char *)&gPlayerSwallowedObjectHandlingState);
        return;
    }
    if (object->gob_type >= 0x39 && object->gob_type <= 0x42) {
        gPlayerSwallowedObjectPending = 1;
        gPlayerPickupSelector = object->gob_type - 0x39;
        player_commit_pending_swallow();
        current_rider_object = object;
        return;
    }
    if (object->gob_type == 0x130) {
        SND_PlayObSound(object, 0x91, 0x80, 0x60);
        if (gPlayerHitPointCount < gPlayerMaxHitPoints) {
            gPlayerHitPointCount = gPlayerHitPointCount + 1;
        }
        current_rider_object = object;
    }
}
}
