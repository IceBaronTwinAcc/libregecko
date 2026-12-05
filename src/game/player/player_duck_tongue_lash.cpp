#include "gex/game/collision_api.h"
#include "gex/game/player_api.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/player.h"
#include "gex/game/input_record.h"
#include "gex/game/object.h"
#include "gex/game/globals.h"

extern "C" {

int player_has_overhead_collision(GXObject *gex);
void player_clear_tongue_lash_flag(void);
void InitPlayerDuckSwallow(GXObject *gex);

void InitPlayerDuck(GXObject *gex);
void player_state_tongue_lash(GXObject *gex);

void PlayerDuckTongueLash(GXObject *gex) {
    int ducked;
    ducked = player_has_overhead_collision(gex);
    if (!draw_character(gBlockAnims, reinterpret_cast<GXObject *>(gex))) {
        player_clear_tongue_lash_flag();
        if (current_rider_object)
            InitPlayerDuckSwallow(gex);
        else
            InitPlayerFall(reinterpret_cast<GXObject *>(gex));
        return;
    }
    if (((!ducked && reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padJustOnButtons.buttonB) ||
         reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padJustOnButtons.buttonC) &&
        !reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padJustOnButtons.buttonA) {
        player_clear_tongue_lash_flag();
        if (current_rider_object)
            InitPlayerDuckSwallow(gex);
        else if (reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padJustOnButtons.buttonB)
            InitPlayerStandJumpStart(gex);
        else
            InitPlayerDuckSpin(gex);
        return;
    }
    if (++gex->gob_work0 >= 1) {
        gex->gob_work0 = 0;
        if (++gex->gob_currentFrameIndex > 7) {
            player_clear_tongue_lash_flag();
            if (current_rider_object)
                InitPlayerDuckSwallow(gex);
            else
                InitPlayerDuck(gex);
            return;
        }
        player_state_tongue_lash(gex);
    }
    player_update_horizontal_motion(reinterpret_cast<GXObject *>(gex));
    player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(gex));
    player_position_caught_object_at_mouth(gex);
}
}
