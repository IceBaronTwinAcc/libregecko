#include "gex/engine/debug.h"
#include "gex/engine/archive_api.h"
#include "gex/game/globals.h"
#include "gex/game/input_api.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"
#include "gex/types.h"
#include "gex/game/globals.h"
#include "gex/engine/glob_scripts.h"
#include "gex/engine/unaligned.h"
#include "gex/game/gob.h"
#include "gex/game/object.h"

// --- init_player_face_swallow ---
extern "C" {

void PlayerFaceSwallow(GXObject *);

void InitPlayerFaceSwallow(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_currentFrameIndex = 0;
    player->gob_work0 = 0;
    player->gob_state = 0x30;
    player->gob_currentFrameGroup = 0x47;
    player_process_caught_object();
    PlayerFaceSwallow(player);
}
}

// --- init_player_face_tongue_lash ---

extern "C" void PlayerFaceTongueLash(GXObject *);
extern "C" void InitPlayerFaceTongueLash(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_currentFrameIndex = 0;
    player->gob_work0 = 0;
    player->gob_work2 = 0;
    player->gob_state = 0x2F;
    player->gob_currentFrameGroup = 0x44;
    PlayerFaceTongueLash(player);
}

// --- init_player_face_turn ---
extern "C" {

extern "C" void PlayerFaceTurn(GXObject *);

extern "C" {
extern int gPlayerSwallowTubeEntryAngle;
}

extern "C" void InitPlayerFaceTurn(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    gPlayerSwallowTubeEntryAngle = player->gob_angle;
    player->gob_state = 0x32;
    player->gob_work0 = 0;
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x00] == 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x01] == 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x02] == 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x03] == 0) {
        gPlayerFaceCrawlTargetAngle = (player->gob_angle + 0x200000) & 0xff0000;
    }
    PlayerFaceTurn(player);
}
}

// --- init_player_face_unspin ---
extern "C" {

extern "C" void PlayerFaceUnspin(GXObject *);

extern "C" void InitPlayerFaceUnspin(GXObject *player) {
    int faceCrawlInputAngle;

    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_state = 0x35;
    player->gob_work0 = 0;
    player->gob_currentFrameGroup = 0x45;
    player->gob_currentFrameIndex = 0x5;
    player->gob_angle = gPlayerFaceSpinAngle;
    faceCrawlInputAngle = player_get_face_crawl_input_angle(player);
    gPlayerFaceSpinAngle = faceCrawlInputAngle;
    PlayerFaceUnspin(player);
}
}

// --- init_player_face_wiggle ---
extern "C" {
extern "C" void InitPlayerFaceWiggle() {}
}

// --- init_player_fall ---
extern "C" {
extern "C" void player_init_fall(GXObject *);
extern "C" void InitPlayerFall(GXObject *player) {
    player->gob_currentFrameGroup = 0x27;
    player->gob_currentFrameIndex = 4;
    player_init_fall(player);
}
}

// --- init_player_go_thru_tube ---
extern "C" {

extern "C" void InitPlayerGoThruTube(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_currentFrameIndex = static_cast<int32_t>(0);
    player->gob_work0 = static_cast<int32_t>(0);
    player->gob_state = static_cast<int32_t>(0x57);
    player->gob_currentFrameGroup = static_cast<int32_t>(0x30);
    player->gob_work1 = static_cast<int32_t>(gObjectOb271Pointer);
    player->gob_xpos = static_cast<int32_t>((((unsigned int)player->gob_xpos & 0xfff00000) | 0x100000));
    player->gob_ypos = static_cast<int32_t>((((unsigned int)player->gob_ypos & 0xfff00000) | 0x100000));
    PlayerGoThruTube(player);
}
}

// --- init_player_inside45_trans_backward ---
extern "C" {
extern "C" void InitPlayerInside45TransBackward() {}
}

// --- init_player_jump_tail_whack ---
extern "C" {

extern void PlayerJumpTailWhack(GXObject *);

void InitPlayerJumpTailWhack(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_currentFrameIndex = 0;
    player->gob_work0 = 0;
    player->gob_state = 0x11;
    player->gob_currentFrameGroup = 0x3B;
    player->gob_yAccl = 0x14000;
    player->gob_maxyVel = 0xE0000;
    if (player_play_voice_clip_if_enabled(0x47) == 0)
        gPlayerVoicePlaybackDelay = 0x66;
    GOB_KeepOutOfTiles(reinterpret_cast<GXObject *>(player));
    PlayerJumpTailWhack(player);
}
}

// --- init_player_jump_tongue_lash ---
extern "C" {

extern "C" void InitPlayerJumpTongueLash(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_currentFrameIndex = 0;
    player->gob_work0 = 0;
    player->gob_work2 = 0;
    player->gob_state = 0x12;
    player->gob_currentFrameGroup = 0x39;
    GOB_KeepOutOfTiles(reinterpret_cast<GXObject *>(player));
    PlayerJumpTongueLash(player);
}
}

// --- init_player_jump_tongue_lash_up ---
extern "C" {

extern "C" void PlayerJumpTongueLashUp(GXObject *);

extern "C" void InitPlayerJumpTongueLashUp(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_work0 = 0;
    player->gob_work2 = 0;
    player->gob_state = 0x14;
    player->gob_currentFrameGroup = 0x37;
    player->gob_currentFrameIndex = 2;
    GOB_KeepOutOfTiles(reinterpret_cast<GXObject *>(player));
    PlayerJumpTongueLashUp(player);
}
}

// --- init_player_launch ---
extern "C" {

void PlayerLaunch(GXObject *);

extern int gPlayerPlayerSwallowTubePlatformStateStateValue;

void InitPlayerLaunch(GXObject *player) {
    int launchHorizontalSpeed;
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_state = 0x53;
    player->gob_currentFrameGroup = 0x27;
    player->gob_currentFrameIndex = 1;
    player->gob_yVel = gPlayerStateWorkValue;
    player->gob_work0 = (gPlayerPlayerStartStandingJumpState == 0 ? 5 : 8);
    player->gob_work1 = gPlayerStateWorkValue;
    player->gob_work2 = gPlayerPlayerSwallowTubePlatformStatePointer;
    launchHorizontalSpeed = gPlayerPlayerSwallowTubePlatformStateStateValue;
    player->gob_yAccl = 0x14000;
    player->gob_maxyVel = 0xe0000;
    player->gob_xVel = launchHorizontalSpeed;
    player->gob_maxxVel = gPlayerMaximumHorizontalSpeed;
    PlayerLaunch(player);
}
}

// --- init_player_launch_tail_bounce ---
extern "C" {

extern "C" void InitPlayerLaunchTailBounce(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_state = 0x54;
    player->gob_currentFrameGroup = 0x2e;
    player->gob_currentFrameIndex = 8;
    player->gob_work0 = gPlayerPlayerSwallowTubePlatformStatePointer;
    player->gob_work1 = gPlayerStateWorkValue;
    player->gob_yVel = gPlayerStateWorkValue;
    player->gob_yAccl = 0x14000;
    player->gob_maxyVel = 0xe0000;
    player->gob_maxxVel = gPlayerMaximumHorizontalSpeed;
    PlayerLaunchTailBounce(player);
}
}

// --- init_player_lookup ---
extern "C" {

extern void PlayerLookup(GXObject *);
void InitPlayerLookup(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_currentFrameIndex = 0;
    player->gob_work0 = 0;
    player->gob_xVel = 0;
    player->gob_state = 6;
    player->gob_currentFrameGroup = 0x37;
    player->gob_xAccl = 0;
    PlayerLookup(player);
}
}

// --- init_player_old_man ---
extern "C" {
void PlayerOldMan(GXObject *);
extern const char kPlayerOldManScriptResourceAssertionText[];
}
extern "C" void InitPlayerOldMan(GXObject *playerState) {
    void *savedArchiveData;
    void *archiveData;
    playerState->gob_state = 0xB;
    savedArchiveData = playerState->load_data();
    archiveData = gArchiveIdlPointer;
    playerState->set_script_ptr(0, nullptr);
    playerState->set_load_data(archiveData);
    if (auto *scripts = gex::first_glob_script_set(gArchiveIdlPointer)) {
        if (auto *first = gex::glob_script_target(scripts, 0))
            playerState->set_script_ptr(0, first);
    }
    if (playerState->script_ptr(0) == nullptr)
        assert_fail(kPlayerOldManScriptResourceAssertionText);
    playerState->set_load_data(savedArchiveData);
    PlayerOldMan(playerState);
}

// --- init_player_outside90_trans ---
extern "C" {

void PlayerPlatSideOutside90Trans();

void InitPlayerOutside90Trans(GXObject *gex) {
    GOB_ResetState(reinterpret_cast<GXObject *>(gex));
    gex->gob_state = 0x51;
    PlayerPlatSideOutside90Trans();
}
}

// --- init_player_plat_air_to_side_crawl ---
extern "C" {

void PlayerPlatAirToSideCrawl(GXObject *gex);
void InitPlayerPlatAirToSideCrawl(GXObject *gex) {
    GOB_ResetState(reinterpret_cast<GXObject *>(gex));
    gex->gob_currentFrameIndex = 0;
    gex->gob_work0 = 0;
    gex->gob_state = 0x4e;
    gex->gob_currentFrameGroup = 0x59;
    u32 sector = ((gex->gob_flags & 0x80000000U) ? 8 : 0) | (gex->gob_angle >> 21);
    switch (sector) {
    case 0:
    case 12:
        gex->gob_ypos -= 0x200000;
        PlayerPlatAirToSideCrawl(gex);
        return;
    case 4:
    case 8:
        gex->gob_ypos -= 0x200000;
        break;
    }
    PlayerPlatAirToSideCrawl(gex);
}
}

// --- init_player_plat_side_crawl ---
extern "C" {

extern "C" void PlayerPlatSideCrawl(GXObject *);

extern "C" void InitPlayerPlatSideCrawl(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_yVel = 0;
    player->gob_xVel = 0;
    player->gob_work0 = 0;
    player->gob_state = 0x50;
    player->gob_currentFrameGroup = 0x49;
    player->gob_currentFrameIndex = 4;
    gPlayerVoicePlaybackDelay = 0x6b;
    PlayerPlatSideCrawl(player);
}
}

#include "gex/types.h"
