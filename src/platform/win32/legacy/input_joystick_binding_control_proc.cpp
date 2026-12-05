#include "gex/types.h"
#include "gex/game/input_record.h"
#include "gex/game/read_actions.inc"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"

extern "C" {
GEX_WINIMPORT long GEX_WINAPI CallWindowProcA(long prev, void *hwnd, unsigned int msg, unsigned int wParam,
                                              long lParam);
extern long gPlayerJoystickBindingState001;
long GEX_WINAPI input_joystick_binding_control_proc(void *hwnd, unsigned int msg, unsigned int wParam, long lParam) {
    if (msg == 0x100 || msg == 0x102 || msg == 0x104)
        return 0;
    return CallWindowProcA(gPlayerJoystickBindingState001, hwnd, msg, wParam, lParam);
}
}

#include "gex/types.h"
