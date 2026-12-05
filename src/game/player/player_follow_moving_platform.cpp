#include "gex/game/level_api.h"
#include "gex/game/globals.h"
#include "gex/game/object.h"
extern "C" {

extern int gPlayerMovingPlatformLastUpdateFrame;

int TILES_CheckXTileClid(void *level, GXObject *gob, int (*callback)(GXObject *, unsigned char *));
int TILES_CheckYTileClid(void *level, GXObject *gob, int (*callback)(GXObject *, unsigned char *));
void player_follow_moving_platform(GXObject *gob) {
    int dy;
    GXObject *platform = static_cast<GXObject *>(platform_support_object);
    if (platform && gGameFrameCounter != gPlayerMovingPlatformLastUpdateFrame) {
        // Apply the platform's displacement only once per frame, even if player state handlers call this twice.
        gPlayerMovingPlatformLastUpdateFrame = gGameFrameCounter;
        dy = platform->gob_ypos - platform->gob_yold;
        gob->gob_xpos += platform->gob_xpos - platform->gob_xold;
        TILES_CheckXTileClid(gBlockAnims, gob, nullptr);
        gob->gob_ypos += dy;
        TILES_CheckYTileClid(gBlockAnims, gob, nullptr);
    }
}
}
