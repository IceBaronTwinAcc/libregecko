extern "C" {
GEX_WINIMPORT int GEX_WINAPI DeleteObject(void *object);
GEX_WINIMPORT int GEX_WINAPI EndDialog(void *hwnd, int result);
GEX_WINIMPORT void *GEX_WINAPI GetDlgItem(void *dlg, int id);
GEX_WINIMPORT long GEX_WINAPI SetWindowLongA(void *hwnd, int index, long value);
GEX_WINIMPORT int GEX_WINAPI SetDlgItemTextA(void *dlg, int id, const char *text);
GEX_WINIMPORT unsigned int GEX_WINAPI GetDlgItemTextA(void *dlg, int id, char *text, int size);
GEX_WINIMPORT int  wsprintfA(char *out, const char *format, ...);
extern void *DAT_00487fc4;
extern void *DAT_00487fcc;
extern long DAT_00487fc8;
extern void *ghInstance_00487f90;
extern char dwNewLong_00405850[];
extern char s_Version__1_00_00451784[];
extern char lpData_00487750[];
void * FUN_00405660_GFXUnk(void *instance, int resource, void **palette);
int GEX_WINAPI window_version_dialog_proc(void *hwnd, unsigned int msg, unsigned int wParam, long lParam)
{
    char format[128];
    char text[128];
    unsigned short id;

    switch (msg) {
    case 2:
        if (DAT_00487fc4) {
            DeleteObject(DAT_00487fc4);
            DAT_00487fc4 = 0;
        }
        if (DAT_00487fcc) {
            DeleteObject(DAT_00487fcc);
            DAT_00487fcc = 0;
        }
        break;
    case 0x110:
        DAT_00487fc4 = FUN_00405660_GFXUnk(ghInstance_00487f90, 0x7b, &DAT_00487fcc);
        DAT_00487fc8 = SetWindowLongA(GetDlgItem(hwnd, 0x417), -4, (long)dwNewLong_00405850);
        SetDlgItemTextA(hwnd, 0x410, s_Version__1_00_00451784);
        GetDlgItemTextA(hwnd, 0x411, format, 0x80);
        wsprintfA(text, format, lpData_00487750);
        SetDlgItemTextA(hwnd, 0x411, text);
        return 1;
    case 0x111:
        id = (unsigned short)wParam;
        if (id == 1 || id == 2)
            EndDialog(hwnd, 0);
        if (id == 3)
            EndDialog(hwnd, 1);
        return 1;
    }
    return 0;
}
}
