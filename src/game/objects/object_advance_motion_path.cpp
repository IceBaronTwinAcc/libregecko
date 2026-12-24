#include "gex/game/object.h"
#include "gex/game/player_api.h"
#include "gex/game/globals.h"
#include "gex/engine/archive_file.h"

extern "C" void object_advance_motion_path(GXObject *object) {
    unsigned int flags;
    if (!object->path_start())
        return;
    flags = (unsigned int)object->gob_work7;
    {
        unsigned int owner_flag = flags & 0x10;
        if (owner_flag) {
            if (!(flags & 0x80000000U)) {
                if (!gPlayerObject)
                    return;
                if (static_cast<GXObject *>(gPlayerObject)->rider() != object && platform_support_object != object &&
                    gPlayerPlayerFaceSupportTransitionsPointer != object &&
                    gPlayerPlayerFaceSupportTransitionsPointerSlot2 != object)
                    return;
            }
        }
    }
    if ((flags & 0x10) && (flags & 0x800))
        object->gob_work7 = static_cast<int32_t>(flags | 0x80000000U);
    flags = (unsigned int)object->gob_work7;
    if (!(flags & 4)) {
        object->gob_work1 += object->gob_work2;
        if (object->gob_work6 && object->gob_work6 < object->gob_work1)
            object->gob_work1 = object->gob_work6;
        if (object->gob_work1 < 0)
            object->gob_work1 = 0;
    }
    int phase = object->gob_work5 + object->gob_work1;
    int steps = phase >> 16;
    object->gob_work5 = phase - (steps << 16);
    if (!steps)
        return;
    const unsigned char *cursor = object->path_cursor();
    do {
        int dx = static_cast<signed char>(cursor[0]);
        int dy = static_cast<signed char>(cursor[1]);
        flags = (unsigned int)object->gob_work7;
        cursor += (flags & 8) ? -2 : 2;
        if (dx == -127) {
            object->gob_flags2 |= 0x20;
            if (flags & 0x4000)
                object->gob_work7 = static_cast<int32_t>(flags ^ 8);
            flags = (unsigned int)object->gob_work7;
            const unsigned char *path = object->path_start();
            const unsigned char *point;
            if (flags & 8) {
                point = path + gex::archive_half(path);
                dx = static_cast<signed char>(point[0]);
                dy = static_cast<signed char>(point[1]);
                cursor = point - 2;
            } else {
                dx = static_cast<signed char>(path[4]);
                dy = static_cast<signed char>(path[5]);
                point = path + 4;
                cursor = point + 2;
            }
            if (flags & 1) {
                object->set_path_cursor(point);
                object->gob_newState = object->gob_state + 1;
                return;
            }
        }
        unsigned int motionX = (unsigned int)dx << 25;
        unsigned int motionY = (unsigned int)dy << 25;
        flags = (unsigned int)object->gob_work7;
        if (flags & 8) {
            motionX = 0U - motionX;
            motionY = 0U - motionY;
        }
        object->gob_yAccl = (int)motionX;
        if (flags & 4) {
            if ((int)motionY > 0)
                object->gob_work1 += object->gob_work2;
            if ((int)motionY < 0)
                object->gob_work1 -= object->gob_work2;
            if (object->gob_work6 && object->gob_work6 < object->gob_work1)
                object->gob_work1 = object->gob_work6;
            if (object->gob_work1 <= 0) {
                object->gob_work1 = -object->gob_work1;
                flags ^= 8;
                object->gob_work7 = static_cast<int32_t>(flags);
                ++steps;
                cursor += (flags & 8) ? -2 : 2;
            }
        }
        object->gob_xpos += (int)motionX >> 9;
        object->gob_ypos += (int)motionY >> 9;
    } while (--steps);
    object->set_path_cursor(cursor);
}
