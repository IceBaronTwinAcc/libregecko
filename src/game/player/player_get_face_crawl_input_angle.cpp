#include "gex/game/input_api.h"
#include "gex/game/object.h"
#include "gex/game/globals.h"

extern "C" {

extern "C" int player_get_face_crawl_input_angle(GXObject *gexAddress) {
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x02] != 0)
        return 0;
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x03] != 0)
        return 0x800000;
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x00] != 0)
        return 0xc00000;
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x01] != 0)
        return 0x400000;
    return gexAddress->gob_angle;
}
}
