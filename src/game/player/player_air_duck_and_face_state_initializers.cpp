#include "gex/game/globals.h"
#include "gex/game/input_api.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"
#include "gex/game/globals.h"
#include "gex/engine/unaligned.h"
#include "gex/game/gob.h"
#include "gex/engine/debug.h"
#include "gex/game/input_record.h"
#include <cstddef>
#include "gex/game/object.h"

// --- init_controllers ---
extern "C" void *memset(void *, int, size_t);

extern "C" void InitControllers(int controllerCount, InputRecord *inputRecords) {
    memset(inputRecords, 0, static_cast<size_t>(controllerCount) * sizeof(InputRecord));
    gInputRecords = inputRecords;
    for (int i = 0; i < controllerCount; ++i) {
        gInputRecords[i].readerIndex = 0;
    }
}

// --- init_player ---
extern "C" {

extern "C" void InitStartDoors();
extern "C" void InitPlayer() {
    gPlayerExtraLifeCount = 3;
    gCollectibleFlyCount = 0;
    player_transition_state = 0;
    InitStartDoors();
    ResetPlayerHP();
}
}

// --- init_player_air_to_face_crawl ---
extern "C" {

extern void PlayerAirToFaceCrawl(GXObject *);
void InitPlayerAirToFaceCrawl(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_currentFrameIndex = 0;
    player->gob_work0 = 0;
    player->gob_ypos -= 0x200000;
    player->gob_state = 0x38;
    player->gob_currentFrameGroup = 0x5b;
    PlayerAirToFaceCrawl(player);
}
}

// --- init_player_air_to_side_crawl ---

extern "C" void PlayerAirToSideCrawl(GXObject *);

extern "C" char kStrPlayerAirDuckBadInitialSideStickAngle[];

extern "C" void InitPlayerAirToSideCrawl(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_currentFrameIndex = 0;
    player->gob_work0 = 0;
    player->gob_state = 0x37;
    player->gob_currentFrameGroup = 0x59;

    switch (((player->gob_flags & 0x80000000) ? 8 : 0) | (static_cast<int32_t>(player->gob_angle) >> 0x15)) {
    case 0:
    case 0xc:
        player->gob_ypos -= 0x200000u;
        if (platform_support_object == 0) {
            player->gob_xpos = player->gob_extra180[1] | 0x1f0000u;
            PlayerAirToSideCrawl(player);
            return;
        }
        break;

    case 2:
    case 0xe:
        if (platform_support_object == 0) {
            player->gob_ypos = player->gob_extra180[2] | 0x1f0000u;
            PlayerAirToSideCrawl(player);
            return;
        }
        break;

    case 4:
    case 8:
        player->gob_ypos -= 0x200000u;
        if (platform_support_object == 0)
            player->gob_xpos = player->gob_extra180[1] & 0xffe00000u;
        break;

    default:
        TracePrintf_Debug(kStrPlayerAirDuckBadInitialSideStickAngle);
        PlayerAirToSideCrawl(player);
        return;
    }

    PlayerAirToSideCrawl(player);
}

// --- init_player_bounce_fall ---
extern "C" {

extern "C" void PlayerBounceFall(GXObject *);
extern "C" void InitPlayerBounceFall(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_currentFrameIndex = 0;
    player->gob_work0 = 0;
    player->gob_state = static_cast<int32_t>(4);
    player->gob_currentFrameGroup = static_cast<int32_t>(0x2e);
    player->gob_angle = 0;
    if (player->gob_yVel > 0x20000)
        player->gob_currentFrameIndex = static_cast<int32_t>(1);
    if (player->gob_yVel > 0x50000)
        player->gob_currentFrameIndex = static_cast<int32_t>(2);
    GX_ResetRotAndScale(reinterpret_cast<GXObject *>(player));
    GOB_KeepOutOfTiles(reinterpret_cast<GXObject *>(player));
    PlayerBounceFall(player);
}
}

// --- init_player_bounce_rise ---
extern "C" {

void PlayerBounceRise(GXObject *);

void InitPlayerBounceRise(GXObject *player) {
    GXObject *attachedObject;
    int riderX;
    int riderOldX;
    int riderDeltaX;
    int playerXVelocity;

    GOB_ResetState(reinterpret_cast<GXObject *>(player));

    player->gob_state = static_cast<int32_t>(5);
    player->gob_work0 = static_cast<int32_t>(5);
    player->gob_currentFrameGroup = static_cast<int32_t>(0x2e);
    player->gob_currentFrameIndex = static_cast<int32_t>(9);

    /* short-circuit && so both failure edges target the single else store */
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x02] != 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x05] != 0) {
        player->gob_yVel = static_cast<int32_t>(0xfff20000);
    } else {
        player->gob_yVel = static_cast<int32_t>(0xfff60000);
    }

    player->gob_yAccl = static_cast<int32_t>(0x14000);
    player->gob_maxyVel = static_cast<int32_t>(0xe0000);
    player->gob_work1 = player->gob_yVel;

    attachedObject = player->rider();
    if (attachedObject != 0) {
        riderX = attachedObject->gob_xpos;
        riderOldX = attachedObject->gob_xold;
        riderDeltaX = riderX - riderOldX; /* difference formed before the xpos load */
        playerXVelocity = (int)player->gob_xVel;
        player->gob_f110 = static_cast<int32_t>(0);
        player->gob_xVel = static_cast<int32_t>((playerXVelocity + riderDeltaX));
    }

    GOB_KeepOutOfTiles(reinterpret_cast<GXObject *>(player));
    PlayerBounceRise(player);
}
}

// --- init_player_bounce_un_fall ---
extern "C" {

extern "C" void InitPlayerBounceUnFall(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_state = 0x59;
    GOB_KeepOutOfTiles(reinterpret_cast<GXObject *>(player));
    PlayerBounceUnFall(player);
}
}

// --- init_player_come_out_tube ---
extern "C" {
void PlayerComeOutTube();
void InitPlayerComeOutTube(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_state = 88;
    PlayerComeOutTube();
}
}

// --- init_player_duck ---
extern "C" {

void PlayerDuck(GXObject *);
void InitPlayerDuck(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_xVel = 0;
    player->gob_xAccl = 0;
    player->gob_angle = 0;
    player->gob_state = 0x1E;
    player->gob_currentFrameGroup = 0x2C;
    player->gob_currentFrameIndex = 1;
    PlayerDuck(player);
}
}

// --- init_player_duck_spin ---
extern "C" {

extern "C" void PlayerDuckSpin(GXObject *);

extern "C" void InitPlayerDuckSpin(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_work0 = 0;
    player->gob_work1 = 0;
    player->gob_work3 = 0;
    player->gob_currentFrameIndex = 0;
    player->gob_xVel = 0;
    player->gob_state = 0x21;
    player->gob_currentFrameGroup = 0x33;
    player->gob_xAccl = 0;
    PlayerDuckSpin(player);
}
}

// --- init_player_duck_spin_around ---
extern "C" {

extern void PlayerDuckSpinAround(GXObject *);
void InitPlayerDuckSpinAround(GXObject *gob) {
    GOB_ResetState(reinterpret_cast<GXObject *>(gob));
    gob->gob_state = 0x22;
    gob->gob_work0 = 0;
    gob->gob_currentFrameGroup = 0x55;
    gob->gob_currentFrameIndex = 3;
    gob->gob_angle = (gob->gob_flags & 0x80000000) ? 0x400000 : 0xc00000;
    gPlayerVoicePlaybackDelay = 0x67;
    PlayerDuckSpinAround(gob);
}
}

// --- init_player_duck_swallow ---
extern "C" {

extern "C" void PlayerDuckSwallow(GXObject *);

extern "C" void InitPlayerDuckSwallow(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_currentFrameIndex = 0;
    player->gob_work0 = 0;
    player->gob_xVel = 0;
    player->gob_state = 0x20;
    player->gob_currentFrameGroup = 0x34;
    player->gob_xAccl = 0;
    player_process_caught_object();
    PlayerDuckSwallow(player);
}
}

// --- init_player_duck_tongue_lash ---
extern "C" {

extern void PlayerDuckTongueLash(GXObject *);
void InitPlayerDuckTongueLash(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_currentFrameIndex = 0;
    player->gob_work0 = 0;
    player->gob_work2 = 0;
    player->gob_xVel = 0;
    player->gob_xAccl = 0;
    player->gob_state = 0x1f;
    player->gob_currentFrameGroup = 0x36;
    PlayerDuckTongueLash(player);
}
}

// --- init_player_duck_unspin ---

extern "C" void PlayerDuckUnspin(GXObject *);

extern "C" void InitPlayerDuckUnspin(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_state = 0x23;
    player->gob_work0 = 0;
    player->gob_currentFrameGroup = 0x33;
    player->gob_currentFrameIndex = 2;
    PlayerDuckUnspin(player);
}

// --- init_player_ducking ---
extern "C" {

void InitPlayerDucking(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_currentFrameIndex = 0;
    player->gob_work0 = 0;
    player->gob_xVel = 0;
    player->gob_state = 0x1d;
    player->gob_currentFrameGroup = 0x2c;
    player->gob_xAccl = 0;
    PlayerDucking(player);
}
}

// --- init_player_face_crawl_to_air ---
extern "C" {

void PlayerFaceCrawlToAir(GXObject *);

void InitPlayerFaceCrawlToAir(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_currentFrameIndex = 0;
    player->gob_work0 = 0;
    player->gob_state = static_cast<int32_t>(0x39);
    player->gob_currentFrameGroup = static_cast<int32_t>(0x5a);
    player->gob_yAccl = static_cast<int32_t>(0x14000);
    player->gob_maxyVel = static_cast<int32_t>(0xe0000);
    player->gob_maxxVel = gPlayerMaximumHorizontalSpeed;
    player->gob_oldContourDist = static_cast<int32_t>(0xffe00000);
    gPlayerSideJumpVelocity = 0xffe00000;
    player->gob_yVel = static_cast<int32_t>(0x20000);
    player->gob_xVel = 0;
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x00] != 0) {
        player->gob_xVel = static_cast<int32_t>(0xfffc0000);
    } else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x01] != 0) {
        player->gob_xVel = static_cast<int32_t>(0x40000);
    }
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x02] != 0) {
        player->gob_yVel = static_cast<int32_t>(0x80000);
    } else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x03] != 0) {
        player->gob_yVel = static_cast<int32_t>(0x40000);
    }
    if (gPlayerCollisionTileResolutionLethalContactsState != 0) {
        player->gob_xVel = static_cast<int32_t>((((int)player->gob_xVel >> 8) * 0x180));
        player->gob_yVel = static_cast<int32_t>((((int)player->gob_yVel >> 8) * 0x180));
    }
    player->gob_work4 = player->gob_xVel;
    player->gob_work5 = player->gob_yVel;
    reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] = 0;
    GOB_KeepOutOfTiles(reinterpret_cast<GXObject *>(player));
    PlayerFaceCrawlToAir(player);
}
}

// --- init_player_face_skew ---
extern "C" {
extern "C" void InitPlayerFaceSkew() {}
}

// --- init_player_face_spin ---
extern "C" {

extern "C" void PlayerFaceSpin(GXObject *);
extern "C" void InitPlayerFaceSpin(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_work0 = 0;
    player->gob_work1 = 0;
    player->set_path_start(nullptr);
    player->gob_state = 0x33;
    player->gob_currentFrameGroup = 0x45;
    player->gob_currentFrameIndex = 0;
    PlayerFaceSpin(player);
}
}

// --- init_player_face_spin_around ---
extern "C" {

extern int gPlayerFaceSpinProbeStartXByFacing;
extern int gPlayerFaceSpinProbeStartYByFacing;
extern int gPlayerFaceSpinProbeStepXByFacing;
extern int gPlayerFaceSpinProbeStepYByFacing;

extern void PlayerFaceSpinAround(GXObject *p);

void InitPlayerFaceSpinAround(GXObject *player) {
    int startX;
    int startY;
    int directionIndex;
    int stepX;
    int stepY;

    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_state = 0x34;
    player->gob_work0 = 0;
    gPlayerFaceSpinAngle = player->gob_angle;
    startX = player->gob_xpos;
    startY = player->gob_ypos;
    player->gob_currentFrameGroup = 0x45;
    directionIndex = (int)((((unsigned int)player->gob_angle + 0x200000u) & 0xC00000u) >> 0x16) << 0x4;
    player->gob_currentFrameIndex = 0x3;
    stepX = gex::byte_offset_ref<int>((char *)&gPlayerFaceSpinProbeStartXByFacing + directionIndex);
    stepY = gex::byte_offset_ref<int>((char *)&gPlayerFaceSpinProbeStartYByFacing + directionIndex);

    do {
        player->gob_xpos = startX + stepX;
        player->gob_ypos = startY + stepY;
        if (player_check_face_crawl_support(reinterpret_cast<void **>(player)) != 0) {
            break;
        }
        stepX = stepX + gex::byte_offset_ref<int>((char *)&gPlayerFaceSpinProbeStepXByFacing + directionIndex);
        stepY = stepY + gex::byte_offset_ref<int>((char *)&gPlayerFaceSpinProbeStepYByFacing + directionIndex);
    } while (stepX != 0 || stepY != 0);

    player->gob_work4 = startX;
    player->gob_work5 = startY;
    gPlayerVoicePlaybackDelay = 0x67;
    PlayerFaceSpinAround(player);
}
}

// --- init_player_face_stick ---
extern "C" {

extern "C" void PlayerFaceStick(GXObject *);

extern "C" void InitPlayerFaceStick(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_yVel = 0;
    player->gob_xVel = 0;
    player->gob_work0 = 0;
    player->gob_state = 0x2e;
    player->gob_currentFrameGroup = 0x43;
    player->gob_currentFrameIndex = 6;
    gPlayerBounceVelocityIndex = 0;
    PlayerFaceStick(player);
}
}
