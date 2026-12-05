#include "gex/game/object.h"
#include "gex/game/collision_api.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"
// platform_resolve_player_crush_contact

extern "C" void platform_resolve_player_crush_contact(GXObject *player, void *platform) {
    if ((static_cast<unsigned int>(player->gob_work7) & 0x10000u) != 0) {
        platform_separate_object_horizontally(reinterpret_cast<GXObject *>(player),
                                              reinterpret_cast<GXObject *>(platform));
        return;
    }
    GOB_KeepOutOfTiles(reinterpret_cast<GXObject *>(platform));
    PlayerKill();
}
