#include "gex/game/player_api.h"
#include <cstring>
// EditedGex's loop and the original REP STOSD both clear exactly 36 words.
extern "C" {
void InitStartDoors(void) {
    std::memset(gLevelStartDoorFlags, 0, sizeof(gLevelStartDoorFlags));
}
}
