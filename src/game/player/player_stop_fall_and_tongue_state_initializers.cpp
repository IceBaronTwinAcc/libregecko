#include "gex/game/collision_api.h"
#include "gex/game/object_api.h"
#include "gex/game/gob.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/player_api.h"
#include "gex/game/globals.h"
#include "gex/engine/audio_api.h"
#include "gex/game/object.h"

// --- init_player_stop_falling ---
extern "C" {

void PlayerStopFalling(void **);

void InitPlayerStopFalling(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(reinterpret_cast<void **>(player)));
    player->gob_currentFrameIndex = 0;
    player->gob_yVel = 0;
    player->gob_work0 = 0;
    player->gob_state = static_cast<int32_t>(0x2d);
    player->gob_currentFrameGroup = static_cast<int32_t>(0x2f);
    player->gob_maxxVel = static_cast<int32_t>(0x90000);
    GX_ResetRotAndScale(reinterpret_cast<GXObject *>(reinterpret_cast<void **>(player)));
    player->gob_xVel = 0;
    player->gob_xAccl = 0;
    gPlayerPlayerStopFallTongueStateStateFlag = 1;
    draw_character(gBlockAnims, reinterpret_cast<GXObject *>(reinterpret_cast<void **>(player)));
    EFECT_AddPuff((int)player->gob_xpos + 0xa0000, (int)player->gob_ypos, (unsigned int)player->gob_flags & 0x80000000,
                  (int)player->gob_angle, (unsigned int)player->gob_flags & 0xf);
    EFECT_AddPuff((int)player->gob_xpos - 0xa0000, (int)player->gob_ypos, (unsigned int)player->gob_flags & 0x80000000,
                  (int)player->gob_angle, (unsigned int)player->gob_flags & 0xf);
    VFX_Play(0xf);
    PlayerStopFalling(reinterpret_cast<void **>(player));
}
}

// --- init_player_tail_bounce ---
extern "C" {
void PlayerTailBounce(void **);

void InitPlayerTailBounce(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(reinterpret_cast<void **>(player)));
    player->gob_state = static_cast<int32_t>(3);
    player->gob_currentFrameIndex = static_cast<int32_t>(3);
    player->gob_currentFrameGroup = static_cast<int32_t>(0x2e);
    player->gob_work0 = 0;
    player->gob_xVel = 0;
    player->gob_xAccl = 0;
    player->gob_angle = 0;
    gPlayerPlayerStopFallTongueStateStateFlag = 1;
    draw_character(gBlockAnims, reinterpret_cast<GXObject *>(reinterpret_cast<void **>(player)));
    EFECT_AddPuff((int)player->gob_xpos, (int)player->gob_ypos, (unsigned int)player->gob_flags & 0x80000000,
                  (int)player->gob_angle, (unsigned int)player->gob_flags & 0xf);
    EFECT_AddPuff((int)player->gob_xpos, (int)player->gob_ypos,
                  ((unsigned int)player->gob_flags & 0x80000000) ^ 0x80000000, (int)player->gob_angle,
                  (unsigned int)player->gob_flags & 0xf);
    int voicePlaybackResult = player_play_voice_clip_if_enabled(0x14);
    if (voicePlaybackResult == 0)
        gPlayerVoicePlaybackDelay = 0x69;
    GOB_KeepOutOfTiles(reinterpret_cast<GXObject *>(reinterpret_cast<void **>(player)));
    PlayerTailBounce(reinterpret_cast<void **>(player));
}
}

// --- init_player_tail_slash ---
extern "C" {

extern "C" void InitPlayerTailSlash(GXObject *player) {
    player->gob_currentFrameIndex = 0;
    PlayerStartTailSlashImpl(player);
}
}

// --- init_player_tongue_lash ---

extern "C" void PlayerTongueLash(void **);

extern "C" void InitPlayerTongueLash(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(reinterpret_cast<void **>(player)));
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x02] != 0) {
        InitPlayerTongueUp(reinterpret_cast<GXObject *>(reinterpret_cast<void **>(player)));
        return;
    }
    int state = (int)player->gob_state;
    if (state == 0x16 || state == 0x18) {
        player->gob_work3 = static_cast<int32_t>(1);
    } else {
        player->gob_work3 = 0;
    }
    player->gob_state = static_cast<int32_t>(0x25);
    player->gob_currentFrameIndex = 0;
    player->gob_work0 = 0;
    player->gob_work2 = 0;
    player->gob_xAccl = 0;
    player->gob_currentFrameGroup = static_cast<int32_t>(0x2d);
    PlayerTongueLash(reinterpret_cast<void **>(player));
}
