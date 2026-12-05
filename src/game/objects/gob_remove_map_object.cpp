#include "gex/game/gob.h"
#include "gex/game/object.h"

extern "C" {

void GOB_RemoveMapObject(GXObject *object) {
    int32_t *intro = object->intro();
    if (intro != nullptr && ((object->gob_flags & 0x80000u) == 0)) {
        uint32_t flags = 0;
        std::memcpy(&flags, reinterpret_cast<unsigned char *>(intro) + 4, sizeof(flags));
        flags &= 0xffff7fffu;
        std::memcpy(reinterpret_cast<unsigned char *>(intro) + 4, &flags, sizeof(flags));
    }
    GOB_RemoveObject(object);
}
}
