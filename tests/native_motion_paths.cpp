#include "gex/engine/archive_file.h"
#include "gex/game/object.h"

extern "C" {
GXObject *gPlayerObject;
void *platform_support_object;
void *gPlayerPlayerFaceSupportTransitionsPointer, *gPlayerPlayerFaceSupportTransitionsPointerSlot2;
void object_advance_motion_path(GXObject *);
}

bool test_native_motion_paths() {
    unsigned char storage[1540]{};
    auto *path = storage + 1;
    gex::write_archive_half(path, 6);
    path[2] = path[8] = 0x81;
    path[4] = 1;
    path[5] = 0xfe;
    path[6] = 3;
    path[7] = 4;
    GXObject object{};
    object.set_path_start(path);
    object.set_path_cursor(path + 8);
    object.gob_work1 = 0x10000;
    object.gob_work7 = 0x4000;
    object_advance_motion_path(&object);
    bool ok = object.gob_xpos == -3 * 0x10000 && object.gob_ypos == -4 * 0x10000 && object.path_cursor() == path + 4 &&
              (object.gob_work7 & 8);
    object_advance_motion_path(&object);
    ok &= object.gob_xpos == -4 * 0x10000 && object.gob_ypos == -2 * 0x10000 && object.path_cursor() == path + 2;
    object_advance_motion_path(&object);
    return ok && object.gob_xpos == -3 * 0x10000 && object.gob_ypos == -4 * 0x10000 &&
           object.path_cursor() == path + 6 && !(object.gob_work7 & 8);
}
