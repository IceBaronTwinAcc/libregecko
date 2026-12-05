#include "gex/game/player_api.h"
#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/game/object.h"

extern "C" {

extern "C" void PlayerSideTailWhap(GXObject *);

void InitPlayerTailWhap(GXObject *player) {
    unsigned int hasFacingTileAttribute;
    int voicePlaybackResult;

    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_state = 0x4c;
    player->gob_currentFrameGroup = 0x4c;
    player->gob_work0 = 0;
    hasFacingTileAttribute = player_probe_facing_tile_attribute_57(player);
    player->gob_currentFrameIndex = (hasFacingTileAttribute != 0) ? 3 : 0;
    voicePlaybackResult = player_play_voice_clip_if_enabled(0x47);
    if (voicePlaybackResult == 0) {
        gPlayerVoicePlaybackDelay = 0x66;
    }
    PlayerSideTailWhap(player);
}
}
