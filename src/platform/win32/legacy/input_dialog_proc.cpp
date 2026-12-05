#include "gex/types.h"
#include "gex/win32_types.h"
#include "gex/game/input_remap.h"
#include "gex/game/input_record.h"
#include "gex/game/read_actions.inc"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"

enum InputDispatch { IDP_NOTIFY = 0, IDP_HELP = 1, IDP_INIT = 2, IDP_COMMAND = 3, IDP_DONE = 4 };
extern "C" {
GEX_WINIMPORT int GEX_WINAPI WinHelpA(void *, const char *, unsigned int, unsigned long);
GEX_WINIMPORT int GEX_WINAPI GetKeyNameTextA(long, char *, int);
GEX_WINIMPORT long GEX_WINAPI SetWindowLongA(void *, int, long);
GEX_WINIMPORT long GEX_WINAPI GetWindowLongA(void *, int);
GEX_WINIMPORT int GEX_WINAPI DeleteObject(void *);
GEX_WINIMPORT void *GEX_WINAPI GetParent(void *);
GEX_WINIMPORT void *GEX_WINAPI GetDlgItem(void *, int);
GEX_WINIMPORT long GEX_WINAPI SendDlgItemMessageA(void *, int, unsigned int, unsigned int, long);
GEX_WINIMPORT int GEX_WINAPI SetDlgItemTextA(void *, int, const char *);
char *strcpy(char *, const char *);
extern void *gMainWindowHandle;
extern char gApplicationHelpFilePath[];
extern void *gInputDialogBitmap;
extern void *gInputDialogPalette;
extern long gInputDialogSubclassProcedure;
extern long gPlayerJoystickBindingState001;
extern void *gPlayerDialogProcPointer001;
extern void *gApplicationInstanceHandle;
extern char gPlayerDialogProcTextBuffer002[];
extern unsigned char kInputDialogMessageDispatchTable[];
void(GEX_WINAPI *pSetTextMarker)(void) = 0;
long GEX_WINAPI gex_recovered_window_transparent_bitmap_control_proc(void *, unsigned int, unsigned int, long);
long GEX_WINAPI gex_recovered_input_key_binding_control_proc(void *, unsigned int, unsigned int, long);
void *gex_recovered_graphics_unknown_handler(void *, int, void **);
int GEX_WINAPI InputDialogProc(void *hwnd, unsigned int msg, unsigned int wParam, long lParam) {
    int i;
    Remap *remapTable = (Remap *)(gPlayerDialogProcTextBuffer002 - 16);
    gPlayerDialogProcPointer001 = hwnd;
    unsigned messageOffset = msg - 0x4e;
    if (0xc3 >= messageOffset) {
        InputDispatch dispatch = (InputDispatch)kInputDialogMessageDispatchTable[0x14 + messageOffset];
        switch (dispatch) {
        case 0: {
            unsigned int notificationCodeIndex = (unsigned int)((NMHDR *)lParam)->code + 0xcd;
            switch (notificationCodeIndex) {
            case 0:
                WinHelpA(gMainWindowHandle, gApplicationHelpFilePath, 1, 0x68);
                break;
            case 2:
                for (i = 0; i != 8; i++) {
                    strcpy(remapTable[i].name, remapTable[i].saved);
                    remapTable[i].key = remapTable[i].defKey;
                }
                SetWindowLongA(hwnd, 0, 1);
                break;
            case 4:
                if (gInputDialogBitmap) {
                    DeleteObject(gInputDialogBitmap);
                    gInputDialogBitmap = 0;
                }
                if (gInputDialogPalette) {
                    DeleteObject(gInputDialogPalette);
                    gInputDialogPalette = 0;
                }
                SetWindowLongA(hwnd, 0, 0);
                return 1;
            case 5:
                gInputDialogBitmap =
                    gex_recovered_graphics_unknown_handler(gApplicationInstanceHandle, 0x7a, &gInputDialogPalette);
                SetWindowLongA(GetParent(hwnd), -0x14, GetWindowLongA(GetParent(hwnd), -0x14) & ~0x400);
                break;
            }
            break;
        }
        case 1: {
            WinHelpA(gMainWindowHandle, gApplicationHelpFilePath, 1, 0x68);
            break;
        }
        case 2: {
            gInputDialogSubclassProcedure =
                SetWindowLongA(GetDlgItem(hwnd, 0x414), -4, (long)gex_recovered_window_transparent_bitmap_control_proc);
            for (i = 0; i != 8; i++) {
                strcpy(remapTable[i].saved, remapTable[i].name);
                remapTable[i].defKey = remapTable[i].key;
                SendDlgItemMessageA(hwnd, remapTable[i].id, 0xc, 0, (long)remapTable[i].name);
                gPlayerJoystickBindingState001 = SetWindowLongA(GetDlgItem(hwnd, remapTable[i].id), -4,
                                                                (long)gex_recovered_input_key_binding_control_proc);
                SetWindowLongA(GetDlgItem(hwnd, remapTable[i].id), -0x15, i);
            }
            return 1;
            break;
        }
        case 3: {
            if (!(unsigned short)(wParam >> 16) && (unsigned short)wParam == 0x404) {
                int(GEX_WINAPI * setDialogItemText)(void *, int, const char *) = SetDlgItemTextA;
                int(GEX_WINAPI * getKeyName)(long, char *, int) = GetKeyNameTextA;
                remapTable[0].key = 0x9480026;
                remapTable[1].key = 0x9500028;
                remapTable[2].key = 0x94b0025;
                remapTable[3].key = 0x94d0027;
                remapTable[4].key = 0x82d0058;
                remapTable[5].key = 0x82c005a;
                remapTable[6].key = 0x82e0043;
                remapTable[7].key = 0x82f0056;
                for (i = 0; i != 8; i++) {
                    getKeyName(remapTable[i].key & 0xffff0000, remapTable[i].name, 0xf);
                    setDialogItemText(hwnd, remapTable[i].id, remapTable[i].name);
                }
            }
            break;
        }
        case 4:
            break;
        }
    }
    return 0;
}
}

#include "gex/types.h"
