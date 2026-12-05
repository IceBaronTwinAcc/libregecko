#include "gex/game/globals.h"
#include "gex/game/input_api.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"
#include "gex/game/globals.h"
#include "gex/engine/unaligned.h"
#include "gex/game/gob.h"
#include "gex/game/input_record.h"
#include "gex/game/object.h"
#include "gex/engine/spatial_sound.h"

// --- init_player_plat_side_getup ---
extern "C" {

void PlayerPlatSideGetup();

void InitPlayerPlatSideGetup(GXObject *gex) {
    GOB_ResetState(reinterpret_cast<GXObject *>(gex));
    gex->gob_state = 0x4f;
    PlayerPlatSideGetup();
}
}

// --- init_player_plat_side_outside90_trans_backward ---
extern "C" {
extern "C" void InitPlayerPlatSideOutside90TransBackward() {}
}

// --- init_player_push ---
extern "C" {

extern void PlayerPush(GXObject *);
void InitPlayerPush(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_currentFrameIndex = 0;
    player->gob_work0 = 0;
    player->gob_xVel = 0;
    player->gob_state = 0xa;
    player->gob_currentFrameGroup = 0x38;
    player->gob_xAccl = 0;
    PlayerPush(player);
}
}

// --- init_player_run ---

extern "C" void PlayerRun(GXObject *);

extern "C" void InitPlayerRun(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_currentFrameIndex = 0;
    player->gob_work0 = 0;
    player->gob_state = 0x16;
    player->gob_currentFrameGroup = 0x26;
    player->gob_maxxVel = 0x90000;
    PlayerRun(player);
}

// --- init_player_run_fall ---
extern "C" {

void InitPlayerRunFall(GXObject *gob) {
    GOB_ResetState(reinterpret_cast<GXObject *>(gob));
    gob->gob_state = 0xf;
    gob->gob_currentFrameGroup = 0x28;
    gob->gob_currentFrameIndex = 3;
    gob->gob_maxxVel = gPlayerMaximumRunSpeed;
    gob->gob_yAccl = 0x14000;
    gob->gob_work0 = 1;
    gob->gob_yAccl = 0x14000;
    gob->gob_maxyVel = 0xe0000;
    GOB_KeepOutOfTiles(reinterpret_cast<GXObject *>(gob));
    PlayerRunFall(gob);
}
}

// --- init_player_run_jump ---
extern "C" {

void PlayerRunJump(GXObject *gex);
void InitPlayerRunJump(GXObject *gex) {
    GXObject *platform;
    int highJump;
    GOB_ResetState(reinterpret_cast<GXObject *>(gex));
    gex->gob_state = 0xe;
    gex->gob_currentFrameGroup = 0x28;
    gex->gob_currentFrameIndex = 2;
    gex->gob_maxxVel = gPlayerMaximumRunSpeed;
    gex->gob_work0 = gPlayerPlayerStartStandingJumpState ? 10 : 7;
    highJump = gPlayerPlayerStartStandingJumpState;
    gex->gob_yAccl = 0x14000;
    gex->gob_maxyVel = 0xe0000;
    gex->gob_yVel = highJump ? -0xe0000 : -0xc8000;
    gex->gob_work3 = 2;
    gex->gob_work1 = gex->gob_yVel;
    platform = gex->rider();
    if (platform) {
        gex->gob_xVel += platform->gob_xpos - platform->gob_xold;
        gex->gob_f110 = 0;
    }
    reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padJustOnButtons.buttonB = 0;
    PlayerRunJump(gex);
}
}

// --- init_player_run_jump_start ---
extern "C" {

extern "C" void InitPlayerRunJumpStart(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_state = 0x2b;
    player->gob_currentFrameGroup = 0x28;
    player->gob_currentFrameIndex = 0;
    player->gob_maxxVel = 0x90000;
    player->gob_work0 = 2;
    player->gob_yVel = -1;
    PlayerRunJumpStart(player);
}
}

// --- init_player_run_skid_stop ---

extern "C" void PlayerRunSkidStop(GXObject *);

extern "C" void InitPlayerRunSkidStop(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_work0 = 0;
    player->gob_xVel = 0;
    player->gob_xAccl = 0;
    player->gob_state = 0x1A;
    player->gob_currentFrameGroup = 0x32;
    player->gob_currentFrameIndex = 3;
    PlayerRunSkidStop(player);
}

// --- init_player_run_skidding ---
extern "C" {

extern void PlayerRunSkidding(GXObject *);
void InitPlayerRunSkidding(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_state = 0x19;
    int sign = player->gob_xVel;
    player->gob_currentFrameGroup = 0x32;
    player->gob_currentFrameIndex = 2;
    player->gob_work0 = 0;
    player->gob_xAccl = (sign < 0) ? 0x30000 : (int)0xfffd0000;
    PlayerRunSkidding(player);
}
}

// --- init_player_run_turn ---
extern "C" {

void InitPlayerRunTurn(GXObject *gob) {
    GOB_ResetState(reinterpret_cast<GXObject *>(gob));
    gob->gob_currentFrameIndex = 0;
    gob->gob_work0 = 0;
    gob->gob_state = 7;
    gob->gob_currentFrameGroup = 0x3e;
    gob->gob_xAccl = (gob->gob_flags & 0x80000000) ? -0x28000 : 0x28000;
    PlayerRunTurn(gob);
}
}

// --- init_player_run_turn_stop ---
extern "C" {

void PlayerRunTurnStop(GXObject *player);
void InitPlayerRunTurnStop(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_work0 = 0;
    player->gob_xVel = 0;
    player->gob_xAccl = 0;
    player->gob_state = 8;
    player->gob_currentFrameGroup = 0x3E;
    player->gob_currentFrameIndex = 1;
    PlayerRunTurnStop(player);
}
}

// --- init_player_shrink_to_tube ---
extern "C" {

extern "C" void InitPlayerShrinkToTube(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_state = 0x56;
    player->gob_work0 = 0;
    SND_PlayObSound(player, 0xEC, 0x80, 0x60);
    PlayerShrinkToTube(player);
}
}

// --- init_player_side_crawl ---
extern "C" {

void PlayerSideCrawl(GXObject *);
void InitPlayerSideCrawl(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    if (platform_support_object) {
        InitPlayerPlatSideCrawl(player);
        return;
    }
    player->gob_state = 0x3d;
    player->gob_currentFrameGroup = 0x49;
    player->gob_currentFrameIndex = 4;
    player->gob_yVel = 0;
    player->gob_xVel = 0;
    player->gob_work0 = 0;
    gPlayerBounceVelocityIndex = 0;
    unsigned int orientationIndex = ((player->gob_flags & 0x80000000u) ? 8u : 0u) | (player->gob_angle >> 21);
    switch (orientationIndex) {
    case 0:
    case 12:
        player->gob_xpos |= 0x1f0000;
        break;
    case 4:
    case 8:
        player->gob_xpos &= 0xffe00000;
        break;
    }
    gPlayerVoicePlaybackDelay = 0x6b;
    PlayerSideCrawl(player);
}
}

// --- init_player_side_getup ---
extern "C" {

void PlayerSideGetup(GXObject *gob);
void InitPlayerSideGetup(GXObject *gex) {
    GOB_ResetState(reinterpret_cast<GXObject *>(gex));
    gex->gob_currentFrameIndex = 0;
    gex->gob_work0 = 0;
    gex->gob_state = 0x46;
    gex->gob_currentFrameGroup = 0x4d;
    if (((gex->gob_flags & 0x80000000 ? 8 : 0) | gex->gob_angle >> 21) == 8)
        gex->gob_flags |= 0x80000000;
    if (gex->gob_flags & 0x80000000)
        gex->gob_xpos += gPlayerSideGetupOffsetX[0];
    else
        gex->gob_xpos -= gPlayerSideGetupOffsetX[0];
    gex->gob_ypos += gPlayerSideGetupOffsetY[0];
    PlayerSideGetup(gex);
}
}

// --- init_player_side_inside45_trans ---
extern "C" {

extern int gPlayerInsideCornerMotionOffsets;

extern void PlayerSideInside45Trans(GXObject *);

void InitPlayerSideInside45Trans(GXObject *player) {
    unsigned int orientationIndex;
    unsigned int quantizedPlayerPosition;
    unsigned int cornerStartPosition;

    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_state = 0x3e;
    player->gob_currentFrameGroup = 0x4f;
    orientationIndex = (((unsigned int)player->gob_flags & 0x80000000) ? 8 : 0) | ((int)player->gob_angle >> 0x15);
    player->gob_work0 = 0;
    player->gob_currentFrameIndex = 0;
    quantizedPlayerPosition = (unsigned int)player->gob_xpos;
    player->gob_xpos = static_cast<int32_t>((quantizedPlayerPosition & 0xffe00000));
    cornerStartPosition =
        (unsigned int)(gex::byte_offset_ref<int>((char *)&kPlayerCornerOffsetsByFacing + orientationIndex * 8) |
                       (quantizedPlayerPosition & 0xffe00000));
    quantizedPlayerPosition = (unsigned int)player->gob_ypos;
    player->gob_xpos = static_cast<int32_t>(cornerStartPosition);
    player->gob_ypos = static_cast<int32_t>((quantizedPlayerPosition & 0xffe00000));
    quantizedPlayerPosition =
        (unsigned int)(gex::byte_offset_ref<int>((char *)&gPlayerInsideCornerStartYOffsetByFacing +
                                                 orientationIndex * 8) |
                       (quantizedPlayerPosition & 0xffe00000));
    player->gob_ypos = static_cast<int32_t>(quantizedPlayerPosition);
    player->gob_xpos = static_cast<int32_t>(
        cornerStartPosition +
        gex::byte_offset_ref<int>(
            (char *)&gPlayerInsideCornerMotionOffsets +
            gex::byte_offset_ref<int>((char *)&gPlayerPlatformTurnXMotionRowByFacing + orientationIndex * 8) * 0x14));
    player->gob_ypos = static_cast<int32_t>(
        quantizedPlayerPosition +
        gex::byte_offset_ref<int>(
            (char *)&gPlayerInsideCornerMotionOffsets +
            gex::byte_offset_ref<int>((char *)&gPlayerPlatformTurnYMotionRowByFacing + orientationIndex * 8) * 0x14));
    PlayerSideInside45Trans(player);
}
}

// --- init_player_side_inside90_trans_backward ---
extern "C" {
extern "C" void InitPlayerSideInside90TransBackward() {}
}
