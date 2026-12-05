#include "gex/game/globals.h"
#include "gex/game/object.h"
#include "gex/engine/quarter_sine.h"
#include "gex/game/gob.h"

// --- oscillating_object_do_it_section ---
extern "C" {

#define TRIG_Q(z)                                                                                                      \
    ((z) > 128 ? -(((z) - 128) > 64 ? gex::quarter_sine(256, -(z)) : gex::quarter_sine(-128, (z)))                     \
               : ((z) > 64 ? gex::quarter_sine(128, -(z)) : gex::quarter_sine(0, (z))))
#define TRIG_A(y) ((y) > 256 ? TRIG_Q((y) % 256) : TRIG_Q(y))
#define TRIG_S(x) ((x) < 0 ? -TRIG_A(-(x)) : TRIG_A(x))
void oscillating_object_do_it(GXObject *object) {
    int amplitude;
    int angle;
    int value;
    int t;
    object->gob_xold = object->gob_xpos;
    object->gob_yold = object->gob_ypos;
    object->gob_oldFlags = object->gob_flags;
    object->gob_oldGroup = object->gob_currentFrameGroup;
    object->gob_oldIndex = object->gob_currentFrameIndex;
    object->gob_leftEdge = 0;
    object->gob_rightEdge = 0;
    object->gob_topEdge = 0;
    object->gob_bottomEdge = 0;
    value = static_cast<int32_t>(object->gob_flags2);
    value = (((value * 2) ^ value) & 0x200) ^ value;
    object->gob_flags2 = static_cast<uint32_t>(value);
    object->gob_flags2 &= 0xfffffeffu;
    if (OBI_CheckRemoveObject(reinterpret_cast<GXObject *>(object)) == 0) {
        if (object->gob_xVel != 0) {
            value = object->gob_yVel + object->gob_xVel;
            object->gob_yVel = value;
            if (value >= 0x10000) {
                t = object->gob_currentFrameIndex + 1;
                object->gob_yVel = value - 0x10000;
                object->gob_currentFrameIndex = t;
            }
        }
        amplitude = object->gob_work6;
        if (amplitude != 0) {
            if ((object->gob_work7 & 1) != 0) {
                angle = (((object->gob_work0 >> 16) + gGameFrameCounter) & 0xffff) * object->gob_work4;
                angle = (angle & 0xff0000) >> 16;
                value = (amplitude >> 1) * TRIG_S(angle);
            } else {
                angle = (((object->gob_work0 >> 16) + gGameFrameCounter) & 0xffff) * object->gob_work4;
                angle = (angle & 0x1ff0000) >> 16;
                if (angle > 255)
                    angle = 512 - angle;
                value = (amplitude * angle << 8) - (amplitude << 15);
            }
            object->gob_xpos = object->gob_work2 + value;
        }
        amplitude = object->gob_work5;
        if (amplitude != 0) {
            if ((object->gob_work7 & 2) != 0) {
                angle = ((object->gob_work0 + gGameFrameCounter) & 0xffff) * object->gob_work3;
                angle = (angle & 0xff0000) >> 16;
                value = (amplitude >> 1) * TRIG_S(angle);
            } else {
                angle = ((object->gob_work0 + gGameFrameCounter) & 0xffff) * object->gob_work3;
                angle = (angle & 0x1ff0000) >> 16;
                if (angle > 255)
                    angle = 512 - angle;
                value = (amplitude * angle << 8) - (amplitude << 15);
            }
            object->gob_ypos = object->gob_work1 + value;
        }
    }
    if (object->gob_f114 == -1)
        object->gob_f110 = 0;
    object->gob_f114 = -1;
}
#undef TRIG_S
#undef TRIG_A
#undef TRIG_Q
}

// --- oscillating_object_init_section ---
extern "C" {
void oscillating_object_init(GXObject *object) {
    object->gob_work2 = object->gob_xpos;
    object->gob_work1 = object->gob_ypos;
}
}
