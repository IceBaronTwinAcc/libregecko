#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/game/globals.h"
#include "gex/game/object.h"
#include "gex/engine/script_api.h"
extern "C" {

void AddVisualScore(GXObject *sourceObject, int scoreToAdd, int xOffset, int yOffset) {
    GXObject *visualScoreObject;

    visualScoreObject = reinterpret_cast<GXObject *>(
        GOB_AddObject(0xd7, sourceObject->gob_xpos + xOffset, sourceObject->gob_ypos + yOffset, gScriptCurrentGlob));
    if (visualScoreObject != nullptr) {
        visualScoreObject->gob_flags |= 0x8000;
        visualScoreObject->gob_maxyVel = static_cast<int32_t>(0x7fff0000);
        visualScoreObject->gob_yVel = static_cast<int32_t>(0xfffe0000);
        visualScoreObject->gob_yAccl = static_cast<int32_t>(0x400);
        visualScoreObject->gob_work0 = scoreToAdd;
        GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(reinterpret_cast<void **>(visualScoreObject)),
                                     reinterpret_cast<GXObject *>(reinterpret_cast<void **>(sourceObject)));
        if (scoreToAdd < 0 && gPlayerExtraLifeCount < 99) {
            gPlayerExtraLifeCount = gPlayerExtraLifeCount - scoreToAdd;
        }
    }
    if (scoreToAdd >= 0) {
        player_transition_state = player_transition_state + scoreToAdd;
    }
}
}
