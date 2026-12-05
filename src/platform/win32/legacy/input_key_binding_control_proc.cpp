#include "gex/types.h"
#include "gex/game/input_remap.h"

extern "C" {
// VC4 orders commutative operands/registers by internal symbol numbering,

GEX_WINIMPORT long GEX_WINAPI CallWindowProcA(long prev, void *hwnd, unsigned int msg, unsigned int wParam,
                                              long lParam);
GEX_WINIMPORT long GEX_WINAPI GetWindowLongA(void *hwnd, int index);
GEX_WINIMPORT int GEX_WINAPI SetDlgItemTextA(void *dlg, int id, const char *text);
GEX_WINIMPORT int GEX_WINAPI GetKeyNameTextA(long lParam, char *keyName, int size);
GEX_WINIMPORT int GEX_WINAPI SetWindowTextA(void *hwnd, const char *text);
char *strcpy(char *, const char *);
extern long gPlayerKeyBindingState001;
extern void *gPlayerKeyBindingPointer001;
extern Remap gKeyBindings[8];
extern unsigned int gRemapKeys[];
long GEX_WINAPI input_key_binding_control_proc(void *hwnd, unsigned int msg, unsigned int wParam, long lParam) {
    int i;
    int bindingIndex;
    int otherIndex;
    char *keyName;

    switch (msg) {
    case 0x100:
    case 0x104:
        if (lParam & 0x20000000)
            return 0;
        for (i = 0; gRemapKeys[i] && gRemapKeys[i] != wParam; i++)
            ;
        if (!gRemapKeys[i])
            return 0;
        bindingIndex = GetWindowLongA(hwnd, -0x15);
        lParam &= 0xffff0000;
        wParam |= lParam;
        for (otherIndex = 0; otherIndex != 8; otherIndex++) {
            if (otherIndex != bindingIndex && gKeyBindings[otherIndex].key == (int)wParam) {
                // Swap the previous binding into the other slot so the same key cannot trigger two actions.
                gKeyBindings[otherIndex].key = gKeyBindings[bindingIndex].key;
                strcpy(gKeyBindings[otherIndex].keyName, gKeyBindings[bindingIndex].keyName);
                SetDlgItemTextA(gPlayerKeyBindingPointer001, gKeyBindings[otherIndex].id,
                                gKeyBindings[otherIndex].keyName);
            }
        }
        keyName = gKeyBindings[bindingIndex].keyName;
        GetKeyNameTextA(lParam, keyName, 0xf);
        gKeyBindings[bindingIndex].key = wParam;
        SetWindowTextA(hwnd, keyName);
        return 0;
    case 0x102:
        return 0;
    }
    return CallWindowProcA(gPlayerKeyBindingState001, hwnd, msg, wParam, lParam);
}
}
#include "gex/types.h"
