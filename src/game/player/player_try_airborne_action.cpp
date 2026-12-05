#include "gex/game/player_api.h"
#include "gex/game/globals.h"

extern "C" int player_try_air_tail_whack(void *);

extern "C" int player_try_airborne_action(void *playerObject) {
    if ((gPlayerPlatformContactPending == 0 &&
         player_try_air_to_face_crawl(reinterpret_cast<GXObject *>(playerObject))) ||
        player_try_air_tail_whack(playerObject) ||
        player_try_air_tongue_lash(reinterpret_cast<GXObject *>(playerObject))) {
        return 1;
    }
    return 0;
}
