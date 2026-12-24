#include "gex/game/globals.h"
#include "gex/engine/unaligned.h"
#include "gex/game/object.h"
#include "gex/game/level_state.h"
#include "gex/game/collision_api.h"
#include "gex/game/level_api.h"
#include "gex/game/player_api.h"
#include "gex/engine/block_requests.h"

// --- collision_resolve_left_wall ---
extern "C" {

int collision_resolve_left_wall_for_object(GXObject *, unsigned short *);

int collision_resolve_left_wall(GXObject *object, void *block) {
    unsigned int id;
    unsigned int xOffset;
    if (gPlayerObject != object) {
        return collision_resolve_left_wall_for_object(object, reinterpret_cast<unsigned short *>(block));
    }
    id = gex::archive_half(static_cast<const unsigned char *>(block) + 2);
    xOffset = (unsigned int)object->gob_extra180[1] & 0x1fffff;
    if ((id & 0xfff) == 0) {
        gPlayerTileCollisionContactCount++;
        if (gPlayerTileCollisionSurfaceHeight < 0) {
            gPlayerTileCollisionSurfaceHeight = (unsigned int)object->gob_extra180[2] & 0xffe00000;
        }
        object->gob_xpos += 0x1fffff - xOffset;
        object->gob_rightEdge = static_cast<int32_t>((((unsigned int)object->gob_extra180[1] & 0xffe00000) + 0x1fffff));
        if (object->gob_leftEdge != 0) {
            collision_kill_player_if_colliding_object(0, object);
        }
        return 1;
    }
    {
        int height = M1_GetContourDataFromID(reinterpret_cast<const gex::LevelState *>(gBlockAnims), id, xOffset);
        if (height != 0 && height - 0x10000 <= (int)((unsigned int)object->gob_extra180[2] & 0x1fffff)) {
            gPlayerTileCollisionContactCount++;
            if (gPlayerTileCollisionSurfaceHeight < 0) {
                gPlayerTileCollisionSurfaceHeight =
                    (((unsigned int)object->gob_extra180[2] & 0xffe00000) + height) - 0x10000;
            }
            object->gob_xpos += 0x1fffff - xOffset;
            object->gob_rightEdge =
                static_cast<int32_t>((((unsigned int)object->gob_extra180[1] & 0xffe00000) + 0x1fffff));
            if (object->gob_leftEdge != 0) {
                collision_kill_player_if_colliding_object(0, object);
            }
            return 1;
        }
    }
    return 0;
}
}

// --- collision_sweep_vertical_for_landing ---
extern "C" {
int GOB_LandedOnContoursWithOffset(void *level, GXObject *object);
int draw_character(void *level, GXObject *obj) {
    int reachedTarget = 0;
    int step;
    volatile int targetY;
    int probeY;
    int landingResult;
    targetY = obj->gob_ypos;
    probeY = obj->gob_yold;
    step = 0x80000;
    if (probeY >= targetY)
        step = -0x80000;
    do {
        probeY += step;
        if (step < 0) {
            if (probeY < targetY) {
                probeY = targetY;
                reachedTarget = 1;
            }
        } else if (probeY > targetY) {
            probeY = targetY;
            reachedTarget = 1;
        }
        obj->gob_ypos = probeY;
        landingResult = GOB_LandedOnContoursWithOffset(level, obj);
        if (landingResult != 0 || reachedTarget)
            return landingResult;
    } while (1);
}
}

// --- collision_tile_left_slot_no_contact ---
extern "C" {
extern "C" unsigned int collision_tile_left_slot_no_contact(void) {
    return 0;
}
}

// --- collision_tile_right_slot_no_contact ---
extern "C" {
extern "C" unsigned int collision_tile_right_slot_no_contact(void) {
    return 0;
}
}

// --- collision_tile_shared_contact_stub ---
extern "C" {
extern "C" unsigned int collision_tile_shared_contact_stub(void) {
    return 0;
}
}
