#pragma once

#include "gex/game/collision.h"
#include "gex/game/collision_records.h"
#include "gex/game/globals.h"
#include "gex/game/hit_area.h"

extern "C" {
int CLD_ComputeAngleEdges(GXObject *gob, AngleEdges *edges);
int CLD_CheckAboveContour(GXObject *gob, CollisionEvent *hit);
void CLD_RemoveObjectCollision(GXObject *object);
void CLD_SetObjectCollisionType(GXObject *object, int collisionType);
void CLID_GenericPlat(GXObject *gob, CollisionEvent *event);
unsigned int GetGlueDist(void *collisionData, GXObject *gob);
void cld_move_list_objects_to_free_pool(void **listHead);
int collision_check_landing_at_current_position(void *object);
unsigned int collision_damage_player_on_tile_touch(GXObject *object);
void collision_kill_player_if_colliding_object(int, GXObject *object);
int collision_kill_player_on_tile_touch(void *object);
unsigned int collision_no_solid_contact(void);
int collision_resolve_ceiling_for_object(GXObject *gob);
int collision_resolve_floor_for_object(GXObject *gob, unsigned short *block);
int collision_resolve_right_wall_for_object(GXObject *gob, unsigned short *block);
int draw_character(void *level, GXObject *obj);
void platform_separate_object_horizontally(GXObject *argument_0, GXObject *argument_1);
}
