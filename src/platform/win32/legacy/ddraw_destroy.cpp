struct IDirectDraw;
struct IDirectDrawVtbl
{
    long (GEX_WINAPI *QueryInterface)(IDirectDraw *, void *, void **);
    unsigned long (GEX_WINAPI *AddRef)(IDirectDraw *);
    unsigned long (GEX_WINAPI *Release)(IDirectDraw *);
};
struct IDirectDraw
{
    IDirectDrawVtbl *lpVtbl;
};

extern "C" IDirectDraw *gDirectDraw;

extern "C" void DDRAW_Destroy(void)
{
    if (gDirectDraw != 0)
    {
        gDirectDraw->lpVtbl->Release(gDirectDraw);
        gDirectDraw = 0;
    }
}

