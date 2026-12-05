#include "gex/game/globals.h"
#include "gex/game/player_api.h"
extern "C" {

void ClearStartDoor(void) {
    gLevelStartDoorFlags[gTransitionLevelId] = 0;
}
}
