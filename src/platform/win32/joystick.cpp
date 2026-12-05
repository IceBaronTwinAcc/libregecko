#include "gex/platform/input.h"

#include <windows.h>
#include <mmsystem.h>

extern "C" bool gex_platform_read_joystick(unsigned id, GexJoystickState *state) {
    JOYINFOEX info{};
    info.dwSize = sizeof(info);
    info.dwFlags = JOY_RETURNX | JOY_RETURNY | JOY_RETURNBUTTONS;
    if (joyGetPosEx(id, &info) != JOYERR_NOERROR)
        return false;
    *state = {info.dwXpos, info.dwYpos, info.dwButtons};
    return true;
}
