extern "C" {
    GEX_WINIMPORT int GEX_WINAPI GetUpdateRect(void* hWnd, void* lpRect, int bErase);
    GEX_WINIMPORT int GEX_WINAPI UpdateWindow(void* hWnd);
    extern void* DAT_004875A0;
    void FUN_00405450(void);
    void FUN_00406C30(void);
}

extern "C" void window_present_backdrop_after_validation(void)
{
    if (GetUpdateRect(DAT_004875A0, 0, 0)) {
        UpdateWindow(DAT_004875A0);
        FUN_00405450();
        FUN_00406C30();
    }
}

extern "C" void GameUnpause_004051d0(void);
extern "C" int gFullscreen_0045103c;
extern "C" void FUN_004013e0_ExitFullscreen_Clean1(int);
extern "C" GEX_WINIMPORT int GEX_WINAPI MessageBoxA(void*, const char*, const char*, unsigned int);
extern "C" void* gMainWindow_004875a0;
extern "C" const char* AreYouSureYouWantToExitGEX_0048a014;
extern "C" const char WindowTitle_GEX[];

extern "C" unsigned int window_confirm_game_exit(void)
{
    int iVar1;
    GameUnpause_004051d0();
    if (gFullscreen_0045103c == 2) {
        FUN_004013e0_ExitFullscreen_Clean1(1);
    }
    iVar1 = MessageBoxA(gMainWindow_004875a0, AreYouSureYouWantToExitGEX_0048a014, WindowTitle_GEX, 0x31);
    return (unsigned int)(iVar1 == 1);
}

extern "C" void GameUnpause_004051d0(void);
extern "C" void FUN_004013E0(int);
extern "C" int DAT_0045103C;
extern "C" const char* STRING_SUREYOUWANTTOENDTHECURRENTGAME_00487fe8;
extern "C" const char WindowTitle_GEX[];
extern "C" void* DAT_004875A0;
extern "C" GEX_WINIMPORT int GEX_WINAPI MessageBoxA(void* hWnd, const char* lpText, const char* lpCaption, unsigned int uType);

extern "C" unsigned int window_confirm_action_in_safe_display_mode(void)
{
    GameUnpause_004051d0();
    if (DAT_0045103C == 2) {
        FUN_004013E0(1);
    }
    return MessageBoxA(DAT_004875A0, STRING_SUREYOUWANTTOENDTHECURRENTGAME_00487fe8, WindowTitle_GEX, 0x31) == 1;
}
