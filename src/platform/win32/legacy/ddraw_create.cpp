typedef unsigned long DWORD;
typedef long HRESULT;
typedef void* HWND;
typedef int BOOL;

struct IDirectDraw;

struct IDirectDrawVtbl {
    HRESULT (GEX_WINAPI *QueryInterface)(IDirectDraw*, const void*, void**);
    unsigned long (GEX_WINAPI *AddRef)(IDirectDraw*);
    unsigned long (GEX_WINAPI *Release)(IDirectDraw*);
    HRESULT (GEX_WINAPI *Compact)(IDirectDraw*);
    HRESULT (GEX_WINAPI *CreateClipper)(IDirectDraw*, DWORD, void**, void*);
    HRESULT (GEX_WINAPI *CreatePalette)(IDirectDraw*, DWORD, void*, void**, void*);
    HRESULT (GEX_WINAPI *CreateSurface)(IDirectDraw*, void*, void**, void*);
    HRESULT (GEX_WINAPI *DuplicateSurface)(IDirectDraw*, void*, void**);
    HRESULT (GEX_WINAPI *EnumDisplayModes)(IDirectDraw*, DWORD, void*, void*, void*);
    HRESULT (GEX_WINAPI *EnumSurfaces)(IDirectDraw*, DWORD, void*, void*, void*);
    HRESULT (GEX_WINAPI *FlipToGDISurface)(IDirectDraw*);
    HRESULT (GEX_WINAPI *GetCaps)(IDirectDraw*, void*, void*);
    HRESULT (GEX_WINAPI *GetDisplayMode)(IDirectDraw*, void*);
    HRESULT (GEX_WINAPI *GetFourCCCodes)(IDirectDraw*, DWORD*, DWORD*);
    HRESULT (GEX_WINAPI *GetGDISurface)(IDirectDraw*, void**);
    HRESULT (GEX_WINAPI *GetMonitorFrequency)(IDirectDraw*, DWORD*);
    HRESULT (GEX_WINAPI *GetScanLine)(IDirectDraw*, DWORD*);
    HRESULT (GEX_WINAPI *GetVerticalBlankStatus)(IDirectDraw*, BOOL*);
    HRESULT (GEX_WINAPI *Initialize)(IDirectDraw*, void*);
    HRESULT (GEX_WINAPI *RestoreDisplayMode)(IDirectDraw*);
    HRESULT (GEX_WINAPI *SetCooperativeLevel)(IDirectDraw*, HWND, DWORD);
};

struct IDirectDraw {
    IDirectDrawVtbl* lpVtbl;
};

extern "C" {
    extern IDirectDraw* gDirectDraw;
    extern HWND gMainWindow;
    extern DWORD gScreenDisplayMode;
    extern DWORD DAT_0049fb8c_CurrentBPPType;
    HRESULT GEX_WINAPI DirectDrawCreate_00409876(void*, IDirectDraw**, void*);
    DWORD DDRAW_GetDisplayMode(void);

    int DDRAW_Create(void)
    {
        HRESULT directDrawCreateResult;
        DWORD mode;
        directDrawCreateResult = DirectDrawCreate_00409876(0, &gDirectDraw, 0);
        if (directDrawCreateResult != 0) {
            return 0;
        }
        gDirectDraw->lpVtbl->SetCooperativeLevel(gDirectDraw, gMainWindow, 8);
        mode = DDRAW_GetDisplayMode();
        gScreenDisplayMode = mode;
        DAT_0049fb8c_CurrentBPPType = mode;
        return 1;
    }
}

