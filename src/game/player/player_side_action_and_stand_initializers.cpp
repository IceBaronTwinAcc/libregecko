#include "gex/game/globals.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/player_api.h"
#include "gex/game/globals.h"
#include "gex/engine/unaligned.h"
#include "gex/game/gob.h"
#include "gex/game/input_record.h"
#include "gex/game/object.h"

// --- init_player_side_outside45_trans ---
extern "C" unsigned char gPlayerOutsideCorner45InitializationOffsets;
extern "C" {

extern int gPlayerSideActionMotionRowByFacing;

extern void PlayerSideOutside45Trans(GXObject *);
void InitPlayerSideOutside45Trans(GXObject *gex) {
    unsigned int direction;
    int position;
    int xPosition;
    direction = (((unsigned int)gex->gob_flags & 0x80000000) ? 8 : 0) | (int)gex->gob_angle >> 0x15;
    GOB_ResetState(reinterpret_cast<GXObject *>(gex));
    gex->gob_work0 = 0;
    gex->gob_currentFrameIndex = 0;
    gex->gob_state = 0x40;
    gex->gob_currentFrameGroup = 0x50;
    position = gex->gob_xpos;
    gex->gob_xpos = position & 0xffe00000;
    xPosition =
        gex::byte_offset_ref<int>((char *)&kPlayerCornerOffsetsByFacing + direction * 8) | (position & 0xffe00000);
    position = gex->gob_ypos;
    gex->gob_xpos = xPosition;
    gex->gob_ypos = position & 0xffe00000;
    position = gex::byte_offset_ref<int>((char *)&gPlayerInsideCornerStartYOffsetByFacing + direction * 8) |
               (position & 0xffe00000);
    gex->gob_ypos = position;
    gex->gob_xpos =
        xPosition + gex::byte_offset_ref<int>(
                        (char *)&gPlayerOutsideCorner45InitializationOffsets +
                        gex::byte_offset_ref<int>((char *)&gPlayerSideActionMotionRowByFacing + direction * 8) * 0x14);
    gex->gob_ypos =
        position +
        gex::byte_offset_ref<int>(
            (char *)&gPlayerOutsideCorner45InitializationOffsets +
            gex::byte_offset_ref<int>((char *)&gPlayerOutsideCorner45YMotionRowByFacing + direction * 8) * 0x14);
    PlayerSideOutside45Trans(gex);
}
}

// --- init_player_side_outside45_trans_backward ---
extern "C" {
extern "C" void InitPlayerSideOutside45TransBackward() {}
}

// --- init_player_side_outside90_trans_backward ---
extern "C" {
extern "C" void InitPlayerSideOutside90TransBackward() {}
}

// --- init_player_side_slap ---
extern "C" {

extern "C" void PlayerSideSlap(GXObject *);

extern "C" void InitPlayerSideSlap(GXObject *player) {
    int actionResult;

    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_state = 0x4b;
    player->gob_work0 = 0;
    actionResult = player_probe_facing_tile_attribute_57(player);
    player->gob_work1 = actionResult;
    player->gob_currentFrameGroup = 0x4b;
    player->gob_currentFrameIndex = 0;
    actionResult = player_play_voice_clip_if_enabled(0x47);
    if (actionResult == 0) {
        gPlayerVoicePlaybackDelay = 0x66;
    }
    PlayerSideSlap(player);
}
}

// --- init_player_side_spin ---
extern "C" {

extern unsigned int gPlayerSideActionFacingByOrientation[];

void InitPlayerSideSlap(GXObject *gex);
void InitPlayerTailWhap(GXObject *gex);
void PlayerSideSpin(GXObject *gex);
void InitPlayerSideSpin(GXObject *gex) {
    unsigned int inputDirection;
    unsigned int facingDirection;
    unsigned int next;
    unsigned int prev;
    inputDirection = *(unsigned int *)(reinterpret_cast<unsigned char *>(&gInputControllers) + 0x20);
    facingDirection =
        gPlayerSideActionFacingByOrientation[(gex->gob_flags & 0x80000000 ? 8 : 0) | gex->gob_angle >> 21];
    GOB_ResetState(reinterpret_cast<GXObject *>(gex));
    next = (facingDirection & 7) + 1;
    prev = ((facingDirection - 2) & 7) + 1;
    if (facingDirection == inputDirection || next == inputDirection || prev == inputDirection) {
        InitPlayerSideSlap(gex);
        return;
    }
    if (inputDirection)
        inputDirection = ((inputDirection + 3) & 7) + 1;
    if (facingDirection == inputDirection || next == inputDirection || prev == inputDirection) {
        InitPlayerTailWhap(gex);
        return;
    }
    gex->gob_state = 0x48;
    gex->gob_work0 = 0;
    gex->gob_work1 = 0;
    gex->gob_work3 = 0;
    gex->gob_currentFrameIndex = 0;
    gex->gob_currentFrameGroup = 0x55;
    PlayerSideSpin(gex);
}
}

// --- init_player_side_spin_around ---

extern "C" void PlayerSideSpinAround(GXObject *);
extern "C" void InitPlayerSideSpinAround(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_state = 0x49;
    player->gob_work0 = 0;
    player->gob_currentFrameGroup = 0x55;
    player->gob_currentFrameIndex = 3;
    gPlayerVoicePlaybackDelay = 0x67;
    PlayerSideSpinAround(player);
}

// --- init_player_side_swallow ---
extern "C" {

extern "C" void PlayerSideSwallow(GXObject *);

extern "C" void InitPlayerSideSwallow(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_currentFrameIndex = 0;
    player->gob_work0 = 0;
    player->gob_state = 0x3c;
    player->gob_currentFrameGroup = 0x57;
    if (current_rider_object != 0) {
        player_process_caught_object();
    }
    PlayerSideSwallow(player);
}
}

// --- init_player_side_tongue_lash ---
extern "C" unsigned char gPlayerSideTongueNextFacingByOrientation;

extern "C" void InitPlayerSideTongueLash90(GXObject *gex);
extern "C" void PlayerSideTongueLash(GXObject *gex);
extern "C" void InitPlayerSideTongueLash(GXObject *gex) {
    unsigned int pad;
    unsigned int direction;
    unsigned int nextDirection;
    unsigned int previousDirection;
    pad = *(unsigned int *)(reinterpret_cast<unsigned char *>(&gInputControllers) + 0x20);
    direction =
        ((unsigned int *)((char *)&gPlayerSideTongueNextFacingByOrientation))[(gex->gob_flags & 0x80000000 ? 8 : 0) |
                                                                              gex->gob_angle >> 21];
    GOB_ResetState(reinterpret_cast<GXObject *>(gex));
    if (pad) {
        nextDirection = (direction & 7) + 1;
        previousDirection = ((direction - 2) & 7) + 1;
        if (pad)
            pad = ((pad + 3) & 7) + 1;
        if (direction == pad || nextDirection == pad || previousDirection == pad) {
            InitPlayerSideTongueLash90(gex);
            return;
        }
    }
    gex->gob_currentFrameIndex = 0;
    gex->gob_work0 = 0;
    gex->gob_state = 0x3a;
    gex->gob_currentFrameGroup = 0x4a;
    gex->gob_work2 = 0;
    PlayerSideTongueLash(gex);
}

// --- init_player_side_tongue_lash90 ---
extern "C" {

extern "C" void PlayerSideTongueLash90(GXObject *);

extern "C" void InitPlayerSideTongueLash90(GXObject *player) {
    int tmp;

    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_currentFrameIndex = 0;
    player->gob_work0 = 0;
    player->gob_work2 = 0;
    player->gob_state = 0x3b;
    player->gob_currentFrameGroup = 0x53;
    tmp = player_probe_facing_tile_attribute_57(player);
    player->gob_work3 = tmp;
    PlayerSideTongueLash90(player);
}
}

// --- init_player_side_u_turn ---
extern "C" {

void PlayerSideUTurn(GXObject *);
int collision_get_wall_tile_flags(gex::LevelState *, unsigned int, unsigned int);

extern int gPlayerSideActionYOffsetByFacing[];
}

extern "C" void InitPlayerSideUTurn(GXObject *gex) {
    unsigned int wallFlags;
    unsigned int direction;

    GOB_ResetState(reinterpret_cast<GXObject *>(gex));
    gex->gob_state = static_cast<int32_t>(0x47);
    gex->gob_currentFrameGroup = static_cast<int32_t>(0x4e);
    direction = ((((unsigned int)gex->gob_flags & 0x80000000) ? 8 : 0)) | ((int)gex->gob_angle >> 0x15);
    gex->gob_work0 = static_cast<int32_t>(0);
    gex->gob_work1 = static_cast<int32_t>(0);
    gex->gob_currentFrameIndex = static_cast<int32_t>(0);
    if (((direction & 1) == 0) && (platform_support_object == 0)) {
        wallFlags = collision_get_wall_tile_flags(
            gBlockAnims, (unsigned int)((int)gex->gob_xpos + gPlayerSideCrawlMotionOffsets[direction].dx * 0x2D0000),
            (unsigned int)((int)gex->gob_ypos + gPlayerSideActionYOffsetByFacing[direction * 2] * 0x2D0000));
        if (wallFlags == 0x15) {
            gex->gob_work1 = static_cast<int32_t>((direction | 0x10));
        }
    }
    PlayerSideUTurn(gex);
}

// --- init_player_side_unspin ---

extern "C" void PlayerSideUnspin(GXObject *);

extern "C" void InitPlayerSideUnspin(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_state = 0x4a;
    player->gob_work0 = 0;
    player->gob_currentFrameGroup = 0x55;
    player->gob_currentFrameIndex = 0x9;
    PlayerSideUnspin(player);
}

// --- init_player_slide45 ---
extern "C" {

extern "C" void InitPlayerSlide45(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_currentFrameIndex = 0;
    player->gob_work0 = 0;
    player->gob_state = 9;
    player->gob_currentFrameGroup = 0x31;
    player->gob_maxxVel = 0x80000;
    player->gob_work1 = 2;
    PlayerSlide45(player);
}
}

// --- init_player_slide45_jump ---

extern "C" void InitPlayerSlide45Jump(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_state = 0x28;
    player->gob_currentFrameIndex = 0;
    player->gob_currentFrameGroup = 0x40;
    player->gob_maxxVel = gPlayerMaximumHorizontalSpeed;
    player->gob_work0 = 0;
    PlayerSlide45Jump(player);
}

// --- init_player_stand ---
extern "C" {

extern void PlayerStand(GXObject *);
void InitPlayerStand(GXObject *gob) {
    GOB_ResetState(reinterpret_cast<GXObject *>(gob));
    if (gob->gob_state == 0xb || gLevelPlayerStandTable)
        gob->gob_work4 = 100;
    else
        gob->gob_work4 = 0;
    gob->gob_currentFrameGroup = 0x29;
    gob->gob_state = 0;
    gob->gob_currentFrameIndex = 0;
    gob->gob_xVel = 0;
    gob->gob_yVel = 0;
    gob->gob_xAccl = 0;
    gob->gob_yAccl = 0;
    gob->gob_work0 = 3;
    GX_ResetRotAndScale(reinterpret_cast<GXObject *>(gob));
    PlayerStand(gob);
}
}

// --- init_player_stand_jump_start ---
extern "C" {

extern "C" void InitPlayerStandJumpStart(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_state = 0x29;
    player->gob_currentFrameIndex = 0;
    player->gob_currentFrameGroup = 0x27;
    player->gob_maxxVel = gPlayerMaximumHorizontalSpeed;
    player->gob_work0 = 0;
    player->gob_yVel = -1;
    PlayerStandJumpStart(player);
}
}

// --- init_player_start_from_camera ---
extern "C" {

extern "C" void InitPlayerStartFromCamera(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_state = static_cast<int32_t>(0x55);
    player->gob_currentFrameGroup = static_cast<int32_t>(0x29);
    player->gob_work0 = 0;
    player->gob_flags = static_cast<uint32_t>(player->gob_flags | 0x80000000);
    PlayerStartFromCamera(player);
}
}
