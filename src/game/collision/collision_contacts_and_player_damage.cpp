#include "gex/game/globals.h"
#include "gex/game/object.h"
#include "gex/engine/level_api.h"
#include "gex/game/collision_api.h"
#include "gex/game/gob.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"

// --- collision_bounce_player_from_ceiling ---
typedef struct JumpStep {
    int xVel;
    int yVel;
    int velocity;
} JumpStep;
extern "C" {

extern int gPlayerDamageBounceParameters[4][3];
void object_finish_tile_animation_immediately(GXObject *gob);
int collision_resolve_ceiling(GXObject *gob, unsigned char *arg);
int collision_bounce_player_from_ceiling(GXObject *gob, unsigned char *arg) {
    GXObject *spawnedObject;
    if (gob == gPlayerObject) {
        if (gTileAnimationObjects[2])
            object_finish_tile_animation_immediately(reinterpret_cast<GXObject *>(gTileAnimationObjects[2]));
        spawnedObject = GOB_AddObject(0x11c, gob->gob_xpos, gob->gob_extra180[2], 0);
        if (spawnedObject) {
            gTileAnimationObjects[2] = spawnedObject;
            spawnedObject->gob_work3 = 2;
        }
        collision_resolve_ceiling(gob, arg);
        gob->gob_xVel = gPlayerDamageBounceParameters[gPlayerBounceVelocityIndex][0];
        gob->gob_yVel = gPlayerDamageBounceParameters[gPlayerBounceVelocityIndex][1];
        gPlayerWallBounceVelocity = -gPlayerDamageBounceParameters[gPlayerBounceVelocityIndex++][2];
        if (gPlayerBounceVelocityIndex == 4)
            gPlayerBounceVelocityIndex--;
        return 0;
    }
    return collision_resolve_ceiling(gob, arg);
}
}

// --- collision_bounce_player_from_floor ---
extern "C" {

extern int gPlayerDamageBounceParameters[4][3];
void object_finish_tile_animation_immediately(GXObject *gob);
int collision_resolve_floor(GXObject *gob, unsigned char *arg);
int collision_bounce_player_from_floor(GXObject *gob, unsigned char *arg) {
    GXObject *spawnedObject;
    if (gPlayerObject == gob) {
        if (gTileAnimationObjects[3])
            object_finish_tile_animation_immediately(reinterpret_cast<GXObject *>(gTileAnimationObjects[3]));
        spawnedObject = GOB_AddObject(0x11c, gob->gob_xpos, gob->gob_extra180[2], 0);
        if (spawnedObject) {
            gTileAnimationObjects[3] = spawnedObject;
            spawnedObject->gob_work3 = 3;
        }
        collision_resolve_floor(gob, arg);
        gob->gob_yVel = -gPlayerDamageBounceParameters[gPlayerBounceVelocityIndex][1];
        gPlayerWallBounceVelocity = gPlayerDamageBounceParameters[gPlayerBounceVelocityIndex++][2];
        if (gPlayerBounceVelocityIndex == 4)
            gPlayerBounceVelocityIndex--;
        return 0;
    }
    return collision_resolve_floor(gob, arg);
}
}

// --- collision_bounce_player_from_right_wall ---
extern "C" {

void object_finish_tile_animation_immediately(GXObject *);
int collision_resolve_right_wall(GXObject *, unsigned char *);
int collision_bounce_player_from_right_wall(GXObject *gob, unsigned char *arg) {
    GXObject *spawnedObject;
    if (gPlayerObject == gob) {
        if (gTileAnimationObjects[1])
            object_finish_tile_animation_immediately(reinterpret_cast<GXObject *>(gTileAnimationObjects[1]));
        spawnedObject = GOB_AddObject(0x11c, gob->gob_extra180[1], gob->gob_ypos, 0);
        if (spawnedObject) {
            gTileAnimationObjects[1] = spawnedObject;
            spawnedObject->gob_work3 = 1;
        }
        collision_resolve_right_wall(gob, arg);
        gob->gob_xVel = -gPlayerWallKnockbackParameters[gPlayerBounceVelocityIndex][0];
        gob->gob_yVel = gPlayerWallKnockbackParameters[gPlayerBounceVelocityIndex][1];
        gPlayerWallBounceVelocity = gPlayerWallKnockbackParameters[gPlayerBounceVelocityIndex][2];
        gPlayerBounceVelocityIndex++;
        if (gPlayerBounceVelocityIndex == 4)
            gPlayerBounceVelocityIndex--;
        return 0;
    }
    return collision_resolve_right_wall(gob, arg);
}
}

// --- collision_check_landing_at_current_position ---
extern "C" {
extern "C" int GOB_LandedOnContours(GXObject *obj, int param);

extern "C" int collision_check_landing_at_current_position(void *object) {
    return GOB_LandedOnContours(static_cast<GXObject *>(object), 0);
}
}

// --- collision_check_lethal_tile_lower_half ---
extern "C" {
extern "C" int collision_check_lethal_tile_lower_half(GXObject *object, void **block) {
    if ((int)((unsigned int)object->gob_extra180[2] & 0x1f0000) >= 0x100000) {
        collision_kill_player_on_tile_touch(object);
        return 1;
    }
    return 0;
}
}

// --- collision_check_segment_against_object_box ---

extern "C" int collision_check_segment_against_object_box(GXObject *gob, int top, int bottom, int left, int right,
                                                          int x0, int y0, int x1, int y1) {
    int dx;
    int dy;
    int xa;
    int xb;
    int ya;
    int yb;
    int objectY;
    int objectX;
    dx = x1 - x0;
    dy = y1 - y0;
    objectY = gob->gob_ypos;
    objectX = gob->gob_xpos;
    top += objectY;
    bottom += objectY;
    left += objectX;
    right += objectX;
    if ((x0 < left && x1 < left) || (x0 > right && x1 > right) || (y0 < top && y1 < top) ||
        (y0 > bottom && y1 > bottom))
        return 0;
    if (dy & 0xffff0000) {
        xa = ((top - y0) >> 8) * (dx >> 8) / (dy >> 16);
        xb = ((bottom - y0) >> 8) * (dx >> 8) / (dy >> 16);
    } else {
        xa = ((top - y0) >> 8) * (dx >> 8);
        xb = ((bottom - y0) >> 8) * (dx >> 8);
    }
    if (dx & 0xffff0000) {
        ya = ((left - x0) >> 8) * (dy >> 8) / (dx >> 16);
        yb = ((right - x0) >> 8) * (dy >> 8) / (dx >> 16);
    } else {
        ya = ((left - x0) >> 8) * (dy >> 8);
        yb = ((right - x0) >> 8) * (dy >> 8);
    }
    xa += x0;
    xb += x0;
    ya += y0;
    yb += y0;
    if ((xa >= left && xa < right) || (xb >= left && xb < right) || (ya >= top && ya < bottom) ||
        (yb >= top && yb < bottom))
        return 1;
    return 0;
}

// --- collision_classify_player_wall_contact ---
extern "C" {

unsigned int player_update_boundary_contact_and_get_previous(GXObject *gob);

int collision_classify_player_wall_contact(GXObject *player) {
    int previousContact = player_update_boundary_contact_and_get_previous(player);
    if (previousContact != 0) {
        int contactClass = 2;
        unsigned int attr = M1_GetBlockAttributeIDAtPos(gBlockAnims, player->gob_xpos, player->gob_ypos);
        if (attr == 0x52)
            contactClass = 8;
        return contactClass;
    }
    return 0;
}
}

// --- collision_damage_player_on_tile_touch ---
extern "C" {
unsigned int collision_damage_player_on_tile_touch(GXObject *object) {
    if (object == gPlayerObject)
        PlayerDamage();
    return 0;
}
}

// --- collision_dispatch_nonsolid_contact_for_nonplayer ---
extern "C" {
int collision_dispatch_nonsolid_contact_for_nonplayer(GXObject *gob, unsigned char *arg) {
    (void)arg;
    if (gob != gPlayerObject)
        return collision_no_solid_contact();
    return 0;
}
}
