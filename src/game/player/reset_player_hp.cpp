#include "gex/game/globals.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"
#include "gex/game/globals.h"
extern "C" {

extern "C" {
extern int gBonusLevelState[7];
}

extern "C" void ResetPlayerHP() {
    int three = 3;
    int zero = 0;
    int minus1 = -1;

    gPlayerHitPointCount = three;
    gPlayerMaxHitPoints = three;
    gBonusLevelState[0] = zero;
    gBonusLevelState[1] = zero;
    gBonusLevelState[2] = zero;
    gBonusLevelState[3] = zero;
    gBonusLevelState[4] = zero;
    gBonusLevelState[5] = zero;
    gBonusLevelState[6] = zero;
    CollectibleReset();
    gEatenObjectQueue[0] = minus1;
    gEatenObjectQueue[1] = minus1;
    gEatenObjectQueue[2] = minus1;
    gPlayerPendingPickupType = minus1;
    gPlayerPendingContactHudIcon = minus1;
    player_reset_powerups(nullptr);
}
}
