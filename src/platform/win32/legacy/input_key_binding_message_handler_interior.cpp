#include "gex/types.h"
#include "gex/win32_types.h"

struct InputRemapInfo {
    DWORD unknown0;
    DWORD keycode;
    int controlId;
    DWORD unknown1[4];
    DWORD field4_0x1c[8];
};

extern "C" InputRemapInfo InputRemapInfo_ARRAY[];
extern "C" char gPlayerKeyBindingTextBuffer001[];
extern "C" void *gPlayerKeyBindingState001;
extern "C" HWND gPlayerKeyBindingPointer001;

extern "C" GEX_WINIMPORT LRESULT GEX_WINAPI CallWindowProcA(void *, HWND, UINT, DWORD, DWORD);
extern "C" GEX_WINIMPORT LONG GEX_WINAPI GetWindowLongA(HWND, int);
extern "C" GEX_WINIMPORT int GEX_WINAPI GetKeyNameTextA(LONG, char *, int);
extern "C" GEX_WINIMPORT int GEX_WINAPI SetDlgItemTextA(HWND, int, const char *);
extern "C" GEX_WINIMPORT int GEX_WINAPI SetWindowTextA(HWND, const char *);
extern "C" char *strcpy(char *, const char *);

extern "C" LRESULT gex_recovered_window_unknown_handler(HWND window, UINT message, DWORD key, DWORD keyData) {
    if (message != 0x100) {
        if (message == 0x102)
            return 0;
        if (message != 0x104)
            return CallWindowProcA(gPlayerKeyBindingState001, window, message, key, keyData);
    }

    if (keyData & 0x20000000)
        return 0;

    DWORD *validKeyCodes = InputRemapInfo_ARRAY[11].field4_0x1c;
    int validKeyIndex = 0;
    if (*validKeyCodes != 0) {
        DWORD *scan = validKeyCodes;
        do {
            if (*scan == key)
                break;
            ++scan;
            ++validKeyIndex;
        } while (*scan != 0);
    }

    if (validKeyCodes[validKeyIndex] == 0)
        return 0;

    LONG selectedBindingIndex = GetWindowLongA(window, -21);
    DWORD scanCodeData = keyData;
    DWORD *currentBindingKey = &InputRemapInfo_ARRAY[0].keycode;
    scanCodeData &= 0xffff0000;
    key |= scanCodeData;
    keyData = scanCodeData;
    int bindingIndex = 0;

    do {
        if (bindingIndex != selectedBindingIndex && *currentBindingKey == key) {
            *currentBindingKey = InputRemapInfo_ARRAY[selectedBindingIndex].keycode;
            char *otherBindingName = (char *)(currentBindingKey - 5);
            strcpy(otherBindingName, gPlayerKeyBindingTextBuffer001 + selectedBindingIndex * 60);
            SetDlgItemTextA(gPlayerKeyBindingPointer001, (int)currentBindingKey[1], otherBindingName);
        }

        currentBindingKey += 15;
        ++bindingIndex;
    } while (currentBindingKey != &InputRemapInfo_ARRAY[8].keycode);

    char *selectedBindingName = gPlayerKeyBindingTextBuffer001 + selectedBindingIndex * 60;
    GetKeyNameTextA((LONG)keyData, selectedBindingName, 15);
    InputRemapInfo_ARRAY[selectedBindingIndex].keycode = key;
    SetWindowTextA(window, selectedBindingName);
    return 0;
}
#include "gex/types.h"
