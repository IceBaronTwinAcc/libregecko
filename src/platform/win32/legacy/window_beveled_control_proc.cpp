typedef struct RECT {
    long left, top, right, bottom;
} RECT;
typedef struct PAINTSTRUCT {
    void *hdc;
    int fErase;
    RECT rcPaint;
    int fRestore;
    int fIncUpdate;
    unsigned char rgbReserved[32];
} PAINTSTRUCT;
extern "C" {
GEX_WINIMPORT long GEX_WINAPI CallWindowProcA(long prev, void *hwnd, unsigned int msg, unsigned int wParam, long lParam);
GEX_WINIMPORT void *GEX_WINAPI BeginPaint(void *hwnd, PAINTSTRUCT *ps);
GEX_WINIMPORT int GEX_WINAPI EndPaint(void *hwnd, const PAINTSTRUCT *ps);
GEX_WINIMPORT int GEX_WINAPI SetMapMode(void *dc, int mode);
GEX_WINIMPORT int GEX_WINAPI GetClientRect(void *hwnd, RECT *rc);
GEX_WINIMPORT unsigned long GEX_WINAPI GetSysColor(int index);
GEX_WINIMPORT void *GEX_WINAPI CreatePen(int style, int width, unsigned long color);
GEX_WINIMPORT void *GEX_WINAPI SelectObject(void *dc, void *object);
GEX_WINIMPORT int GEX_WINAPI DeleteObject(void *object);
GEX_WINIMPORT int GEX_WINAPI MoveToEx(void *dc, int x, int y, void *point);
GEX_WINIMPORT int GEX_WINAPI LineTo(void *dc, int x, int y);
extern long DAT_004626d0;
long GEX_WINAPI window_beveled_control_proc(void *hwnd, unsigned int msg, unsigned int wParam, long lParam)
{
    PAINTSTRUCT ps;
    RECT rc;
    void *dc;
    void *light;
    void *dark;
    void *oldPen;
    int oldMode;

    switch (msg) {
    case 0xf:
        dc = BeginPaint(hwnd, &ps);
        oldMode = SetMapMode(dc, 1);
        GetClientRect(hwnd, &rc);
        light = CreatePen(0, 1, GetSysColor(0x14));
        dark = CreatePen(0, 1, GetSysColor(0x10));
        oldPen = SelectObject(dc, dark);
        MoveToEx(dc, rc.right, 0, 0);
        LineTo(dc, rc.right, rc.bottom);
        SelectObject(dc, light);
        LineTo(dc, 0, 0);
        LineTo(dc, rc.right, 0);
        SelectObject(dc, oldPen);
        DeleteObject(light);
        DeleteObject(dark);
        SetMapMode(dc, oldMode);
        EndPaint(hwnd, &ps);
        return 0;
    case 0x14:
        return 0;
    }
    return CallWindowProcA(DAT_004626d0, hwnd, msg, wParam, lParam);
}
}
