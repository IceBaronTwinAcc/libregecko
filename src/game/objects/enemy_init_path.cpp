#include "gex/game/object.h"
extern "C" {
void EnemyInitPath(GXObject *object) {
    if (const uint8_t *path = object->path_start()) {
        object->set_path_cursor(path + 4);
        object->gob_work7 &= 0xfffffff7;
    }
}
}
