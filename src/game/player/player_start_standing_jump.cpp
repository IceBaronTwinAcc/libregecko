#include "gex/game/input_api.h"
#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/game/input_record.h"
#include "gex/game/object.h"

extern "C" {

void player_start_standing_jump(GXObject *gex) {
    GXObject *platform;
    int highJump;
    int jumpSpeed;
    GOB_ResetState(reinterpret_cast<GXObject *>(gex));
    gex->gob_state = 0xc;
    gex->gob_currentFrameGroup = 0x27;
    gex->gob_currentFrameIndex = 2;
    gex->gob_maxxVel = gPlayerMaximumHorizontalSpeed;
    gex->gob_work0 = gPlayerPlayerStartStandingJumpState ? 8 : 5;
    highJump = gPlayerPlayerStartStandingJumpState;
    jumpSpeed = highJump ? -0xe0000 : -0xc3333;
    gex->gob_work2 = 0;
    gex->gob_yAccl = 0x14000;
    gex->gob_work3 = 2;
    gex->gob_maxyVel = 0xe0000;
    gex->gob_yVel = jumpSpeed;
    platform = gex->rider();
    if (platform) {
        // Carry the moving platform's horizontal motion into the jump so takeoff does not cancel it.
        gex->gob_xVel += platform->gob_xpos - platform->gob_xold;
        gex->gob_f110 = 0;
    }
    gex->gob_work1 = jumpSpeed;
    reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padJustOnButtons.buttonB = 0;
}
}
