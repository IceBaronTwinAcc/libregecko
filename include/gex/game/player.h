#pragma once

#include "gex/game/globals.h"
#include "gex/game/object.h"

extern "C" {
void player_update_horizontal_motion(GXObject *player);
void player_update_vertical_motion(GXObject *player);
void player_check_horizontal_tile_collision(void *level, GXObject *player);
int player_apply_pending_vertical_impulse(GXObject *player);
int player_try_land_on_contour(GXObject *player, int deltaY);
void player_apply_horizontal_input_in_air(GXObject *player, int accel);
void player_spawn_splash_on_boundary_crossing(GXObject *player);
void InitPlayerFall(GXObject *player);
void player_state_unknown(GXObject *player);
}
