#include "gex/types.h"
#include "gex/win32_types.h"
#include "gex/game/input_remap.h"

typedef struct JOYINFO {
    unsigned int wXpos, y, z, b;
} JOYINFO;
typedef struct JOYCAPSA {
    unsigned short wMid, wPid;
    char szPname[32];
    unsigned int wXmin, wXmax, wYmin, wYmax;
    unsigned char rest[0x194 - 0x34];
} JOYCAPSA;
typedef struct STARTUPINFOA {
    unsigned long cb;
    unsigned long rest[16];
} STARTUPINFOA;
typedef struct PROCESS_INFORMATION {
    void *hProcess, *hThread;
    unsigned long dwProcessId, dwThreadId;
} PROCESS_INFORMATION;
extern "C" {
GEX_WINIMPORT int GEX_WINAPI WinHelpA(void *, const char *, unsigned int, unsigned long);
GEX_WINIMPORT long GEX_WINAPI SetWindowLongA(void *, int, long);
GEX_WINIMPORT long GEX_WINAPI GetWindowLongA(void *, int);
GEX_WINIMPORT int GEX_WINAPI DeleteObject(void *);
GEX_WINIMPORT void *GEX_WINAPI GetParent(void *);
GEX_WINIMPORT void *GEX_WINAPI GetDlgItem(void *, int);
GEX_WINIMPORT int GEX_WINAPI EnableWindow(void *, int);
GEX_WINIMPORT int GEX_WINAPI CheckDlgButton(void *, int, unsigned int);
GEX_WINIMPORT int GEX_WINAPI SetDlgItemTextA(void *, int, const char *);
GEX_WINIMPORT int wsprintfA(char *, const char *, ...);
GEX_WINIMPORT void *GEX_WINAPI GetFocus(void);
GEX_WINIMPORT int GEX_WINAPI CreateProcessA(const char *, char *, void *, void *, int, unsigned long, void *,
                                            const char *, STARTUPINFOA *, PROCESS_INFORMATION *);
GEX_WINIMPORT int GEX_WINAPI CloseHandle(void *);
GEX_WINIMPORT unsigned int GEX_WINAPI joyGetNumDevs(void);
GEX_WINIMPORT unsigned int GEX_WINAPI joyGetDevCapsA(unsigned int, JOYCAPSA *, unsigned int);
GEX_WINIMPORT unsigned int GEX_WINAPI joyGetPos(unsigned int, JOYINFO *);
char *strcpy(char *, const char *);
extern Remap gKeyBindings[12];
extern void *gPlayerDialogProcPointer001;
extern void *gMainWindowHandle;
extern char gApplicationHelpFilePath[];
extern int gPlayerInputJoystickOptionsDialogProcTable, gPlayerJoystickOptionsState002;
extern void *gJoystickBindingDialogHandle, *gInputDialogBitmap, *gInputDialogPalette;
extern long gInputDialogSubclassProcedure, gPlayerJoystickBindingState001;
extern void *gApplicationInstanceHandle;
extern int gPlayerJoystickOptionsState001;
extern unsigned int gJoystickXAxisCenter, gJoystickYAxisCenter, gJoystickXAxisDeadzone, gJoystickYAxisDeadzone;
extern char gInputDialogWindowProcedure[], gJoystickButtonNameFormat[], kStrJoystickOptionsAuxiliaryProcessCommand[];
extern STARTUPINFOA gStartupInfo;
extern PROCESS_INFORMATION gProcessInfo;
void *graphics_load_bitmap_resource(void *, int, void **);
int input_first_pressed_button_index(unsigned int);
void *memset(void *, int, unsigned int);
long GEX_WINAPI input_joystick_binding_control_proc(void *, unsigned int, unsigned int, long);
}
extern "C" int GEX_WINAPI input_joystick_options_dialog_proc(void *hwnd, unsigned int msg, unsigned int wParam,
                                                             long lParam) {
    int n, j, buttonMask;
    JOYINFO info;
    JOYCAPSA caps;
    unsigned int xAxisRange;
    gPlayerDialogProcPointer001 = hwnd;
    switch (msg) {
    case 0x4e:
        switch (((NMHDR *)lParam)->code) {
        case -205:
            WinHelpA(gMainWindowHandle, gApplicationHelpFilePath, 1, 0x67);
            break;
        case -203:
            for (n = 8; n != 12; n++) {
                strcpy(gKeyBindings[n].name, gKeyBindings[n].saved);
                gKeyBindings[n].key = gKeyBindings[n].defKey;
            }
            gPlayerInputJoystickOptionsDialogProcTable = gPlayerJoystickOptionsState002;
            gJoystickBindingDialogHandle = 0;
            SetWindowLongA(hwnd, 0, 1);
            break;
        case -201:
            if (gInputDialogBitmap) {
                DeleteObject(gInputDialogBitmap);
                gInputDialogBitmap = 0;
            }
            if (gInputDialogPalette) {
                DeleteObject(gInputDialogPalette);
                gInputDialogPalette = 0;
            }
            SetWindowLongA(hwnd, 0, 0);
            gJoystickBindingDialogHandle = 0;
            return 1;
        case -200:
            gInputDialogBitmap = graphics_load_bitmap_resource(gApplicationInstanceHandle, 0x79, &gInputDialogPalette);
            SetWindowLongA(GetParent(hwnd), -0x14, GetWindowLongA(GetParent(hwnd), -0x14) & ~0x400);
            gPlayerJoystickOptionsState001 = 0;
            if (joyGetNumDevs() && !joyGetDevCapsA(0, &caps, 0x194) && !joyGetPos(0, &info)) {
                gPlayerJoystickOptionsState001 = 1;
                xAxisRange = caps.wXmax - caps.wXmin;
                gJoystickXAxisCenter = xAxisRange >> 1;
                gJoystickYAxisCenter = (caps.wYmax - caps.wYmin) >> 1;
                gJoystickXAxisDeadzone = xAxisRange / 5;
                gJoystickYAxisDeadzone = (caps.wYmax - caps.wXmin) / 5;
            }
            if (gPlayerJoystickOptionsState001) {
                gJoystickBindingDialogHandle = hwnd;
                EnableWindow(GetDlgItem(hwnd, 0x418), 1);
                CheckDlgButton(hwnd, 0x418, gPlayerInputJoystickOptionsDialogProcTable != -1);
            } else {
                gPlayerInputJoystickOptionsDialogProcTable = -1;
                CheckDlgButton(hwnd, 0x418, 0);
                EnableWindow(GetDlgItem(hwnd, 0x418), 0);
            }
            break;
        }
        break;
    case 0x53:
        WinHelpA(gMainWindowHandle, gApplicationHelpFilePath, 1, 0x67);
        break;
    case 0x110:
        gInputDialogSubclassProcedure = SetWindowLongA(GetDlgItem(hwnd, 0x413), -4, (long)gInputDialogWindowProcedure);
        for (n = 0; n != 4; n++) {
            if (gKeyBindings[n + 8].key)
                wsprintfA(gKeyBindings[n + 8].name, gJoystickButtonNameFormat,
                          input_first_pressed_button_index(gKeyBindings[n + 8].key) + 1);
            else
                gKeyBindings[n + 8].name[0] = 0;
            strcpy(gKeyBindings[n + 8].saved, gKeyBindings[n + 8].name);
            gKeyBindings[n + 8].defKey = gKeyBindings[n + 8].key;
            SetDlgItemTextA(hwnd, gKeyBindings[n + 8].id, gKeyBindings[n + 8].name);
            gPlayerJoystickBindingState001 =
                SetWindowLongA(GetDlgItem(hwnd, gKeyBindings[n + 8].id), -4, (long)input_joystick_binding_control_proc);
            SetWindowLongA(GetDlgItem(hwnd, gKeyBindings[n + 8].id), -0x15, n);
        }
        return 1;
    case 0x111:
        if (!(unsigned short)(wParam >> 16) && (unsigned short)wParam == 0x402) {
            memset(&gStartupInfo, 0, sizeof(gStartupInfo));
            gStartupInfo.cb = 0x44;
            if (CreateProcessA(0, kStrJoystickOptionsAuxiliaryProcessCommand, 0, 0, 0, 0, 0, 0, &gStartupInfo,
                               &gProcessInfo)) {
                CloseHandle(gProcessInfo.hThread);
                CloseHandle(gProcessInfo.hProcess);
            }
            break;
        }
        if (!(unsigned short)(wParam >> 16) && (unsigned short)wParam == 0x3f8) {
            gKeyBindings[8].key = 2;
            gKeyBindings[9].key = 4;
            gKeyBindings[10].key = 1;
            gKeyBindings[11].key = 8;
            wsprintfA(gKeyBindings[8].name, gJoystickButtonNameFormat,
                      input_first_pressed_button_index(gKeyBindings[8].key) + 1);
            wsprintfA(gKeyBindings[9].name, gJoystickButtonNameFormat,
                      input_first_pressed_button_index(gKeyBindings[9].key) + 1);
            wsprintfA(gKeyBindings[10].name, gJoystickButtonNameFormat,
                      input_first_pressed_button_index(gKeyBindings[10].key) + 1);
            wsprintfA(gKeyBindings[11].name, gJoystickButtonNameFormat,
                      input_first_pressed_button_index(gKeyBindings[11].key) + 1);
            SetDlgItemTextA(hwnd, gKeyBindings[8].id, gKeyBindings[8].name);
            SetDlgItemTextA(hwnd, gKeyBindings[9].id, gKeyBindings[9].name);
            SetDlgItemTextA(hwnd, gKeyBindings[10].id, gKeyBindings[10].name);
            SetDlgItemTextA(hwnd, gKeyBindings[11].id, gKeyBindings[11].name);
        }
        if (!(unsigned short)(wParam >> 16) && (unsigned short)wParam == 0x418)
            gPlayerInputJoystickOptionsDialogProcTable = gPlayerInputJoystickOptionsDialogProcTable == -1 ? 0 : -1;
        break;
    case 0x590:
        if (GetFocus() && GetWindowLongA(GetFocus(), -4) == (long)input_joystick_binding_control_proc) {
            n = GetWindowLongA(GetFocus(), -0x15);
            buttonMask = 1 << (wParam - 1);
            for (j = 0; j != 4; j++)
                if (j != n && gKeyBindings[j + 8].key == buttonMask) {
                    strcpy(gKeyBindings[j + 8].name, gKeyBindings[n + 8].name);
                    gKeyBindings[j + 8].key = gKeyBindings[n + 8].key;
                    SetDlgItemTextA(hwnd, gKeyBindings[j + 8].id, gKeyBindings[j + 8].name);
                }
            wsprintfA(gKeyBindings[n + 8].name, gJoystickButtonNameFormat, wParam);
            SetDlgItemTextA(hwnd, gKeyBindings[n + 8].id, gKeyBindings[n + 8].name);
            gKeyBindings[n + 8].key = buttonMask;
        }
        break;
    }
    return 0;
}
#include "gex/types.h"
