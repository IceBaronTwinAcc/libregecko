#include "gex/platform/input.h"

extern "C" bool gex_platform_read_joystick(unsigned, GexJoystickState *) {
    return false;
}
