#include "gex/game/globals.h"
#include "gex/game/object.h"
extern "C" {

extern "C" unsigned int player_set_stop_flag(void) {
    gPlayerHorizontalStopDetected = 1;
    return 0;
}

extern "C" int player_set_stop_flag_tile_callback(GXObject *object, unsigned char *block) {
    (void)object;
    (void)block;
    return static_cast<int>(player_set_stop_flag());
}
}
