#include "gex/game/gob.h"
#include "gex/game/object.h"
#include "gex/engine/archive_file.h"

extern "C" {

void GOB_RemoveMapObject(GXObject *object) {
    auto *intro = reinterpret_cast<unsigned char *>(object->intro());
    if (intro != nullptr && ((object->gob_flags & 0x80000u) == 0)) {
        gex::write_archive_word(intro + 4, gex::archive_word(intro + 4) & 0xffff7fffu);
    }
    GOB_RemoveObject(object);
}
}
