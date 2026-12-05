#pragma once

#include "gex/game/globals.h"
#include "gex/game/input_record.h"
#include "gex/game/player.h"
#include "gex/game/string_resources.h"
#include "gex/game/voice_animation.h"

typedef struct AnimEntry {
    int key;
    int unk4;
    int unk8;
} AnimEntry;

extern "C" {
extern VoiceAnim gResultsVoiceAnimations[6];
extern int gGameOverTvStaticDrawTiles[10][3];
extern AnimEntry gMenuButtonAssignmentTable[];
extern int gMenuButtonNameLookup[];
void AddVisualScore(GXObject *sourceObject, int scoreToAdd, int xOffset, int yOffset);
void AddVisualScoreFromTable(void **argument_0, int argument_1, int argument_2);
}
