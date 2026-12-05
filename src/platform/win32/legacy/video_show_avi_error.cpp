#include "gex/types.h"
#include "gex/win32_types.h"
#include "gex/game/core_api.h"
extern "C" DWORD(GEX_WINAPI *gGraphicsVideoShowAviErrorCallback)(DWORD, CHAR *);
extern "C" BOOL(GEX_WINAPI *gGraphicsVideoShowAviErrorCallbackSlot2)(DWORD, CHAR *, UINT);

extern "C" const CHAR kStrVideoShowAviAviERRORSS[];
extern "C" void video_show_avi_error(DWORD mciError) {
    CHAR systemErrorText[512];
    CHAR mciErrorText[512];
    gGraphicsVideoShowAviErrorCallback(0x200, systemErrorText);
    gGraphicsVideoShowAviErrorCallbackSlot2(mciError, mciErrorText, 0x200);
    WinShowError(0, kStrVideoShowAviAviERRORSS, mciErrorText, systemErrorText);
}