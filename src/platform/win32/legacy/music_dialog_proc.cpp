#include "gex/engine/audio_api.h"
#include "gex/types.h"
#include "gex/win32_types.h"
#include "gex/engine/sound_worker.h"
#include "gex/platform/audio.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"

extern "C" {
GEX_WINIMPORT int GEX_WINAPI WinHelpA(void *, const char *, unsigned int, unsigned long);
GEX_WINIMPORT long GEX_WINAPI SetWindowLongA(void *, int, long);
GEX_WINIMPORT long GEX_WINAPI GetWindowLongA(void *, int);
GEX_WINIMPORT int GEX_WINAPI DeleteObject(void *);
GEX_WINIMPORT unsigned int GEX_WINAPI IsDlgButtonChecked(void *, int);
GEX_WINIMPORT int GEX_WINAPI CheckDlgButton(void *, int, unsigned int);
GEX_WINIMPORT void *GEX_WINAPI GetParent(void *);
GEX_WINIMPORT void *GEX_WINAPI GetDlgItem(void *, int);
GEX_WINIMPORT long GEX_WINAPI SendMessageA(void *, unsigned int, unsigned int, long);
GEX_WINIMPORT int GEX_WINAPI EnableWindow(void *, int);
GEX_WINIMPORT int GEX_WINAPI GetDlgCtrlID(void *);
extern void *gMainWindow;
extern char gApplicationHelpFilePath[];
extern void *gMusicDialogBitmap;
extern void *gMusicDialogPalette;
extern long gMusicDialogSubclassProcedure;
extern long gAudioMusicDialogState001;
extern char gMusicDialogOriginalWindowProcedure[];
extern char gMusicDialogTrackbarWindowProcedure[];
extern void *ghInstance;

extern int gAudioOptionsEffectsVolume;
extern int gAudioOptionsVoiceEnabled;
extern int gAudioOptionsMusicEnabled;
extern int gAudioOptionsEffectsVolumeControl;
extern int gAudioOptionsVoiceVolume;
extern int gAudioOptionsMusicVolume;

void *graphics_load_bitmap_resource(void *, int, void **);
void SetSoundEffectVolume(int, int);
void SetVoiceVolume(int, int);
void SetMusicVolume(int, int);

int GEX_WINAPI MusicDialogProc(void *hwnd, unsigned int msg, unsigned int wParam, long lParam) {
    int volume;
    switch (msg) {
    case 0x4e:
        switch (((NMHDR *)lParam)->code) {
        case -205:
            WinHelpA(gMainWindow, gApplicationHelpFilePath, 1, 0x66);
            break;
        case -203:
            gAudioOptionsEffectsVolume = gAudioEffectsEnabledOption;
            gAudioOptionsVoiceEnabled = gAudioVoiceEnabledOption;
            gAudioOptionsMusicEnabled = gAudioMusicEnabledOption;
            gAudioOptionsEffectsVolumeControl = gAudioSoundEffectsVolume;
            gAudioOptionsVoiceVolume = gAudioVoiceVolume;
            gAudioOptionsMusicVolume = gAudioMusicVolume;
            SetWindowLongA(hwnd, 0, 1);
            return 0;
        case -201:
            if (gMusicDialogBitmap) {
                DeleteObject(gMusicDialogBitmap);
                gMusicDialogBitmap = 0;
            }
            if (gMusicDialogPalette) {
                DeleteObject(gMusicDialogPalette);
                gMusicDialogPalette = 0;
            }
            SetWindowLongA(hwnd, 0, ((NMHDR *)lParam)->code == -202);
            return ((NMHDR *)lParam)->code != -202;
        case -200:
            gMusicDialogBitmap = graphics_load_bitmap_resource(ghInstance, 0x78, &gMusicDialogPalette);
            SetWindowLongA(GetParent(hwnd), -0x14, GetWindowLongA(GetParent(hwnd), -0x14) & ~0x400);
            SendMessageA(GetDlgItem(hwnd, 0x3fb), 0x406, 1, 0x640000);
            SendMessageA(GetDlgItem(hwnd, 0x3fb), 0x405, 1, 100 - gAudioOptionsEffectsVolumeControl);
            SendMessageA(GetDlgItem(hwnd, 0x3fc), 0x406, 1, 0x640000);
            SendMessageA(GetDlgItem(hwnd, 0x3fc), 0x405, 1, 100 - gAudioOptionsVoiceVolume);
            SendMessageA(GetDlgItem(hwnd, 0x3fa), 0x406, 1, 0x640000);
            SendMessageA(GetDlgItem(hwnd, 0x3fa), 0x405, 1, 100 - gAudioOptionsMusicVolume);
            CheckDlgButton(hwnd, 0x3fd, gAudioOptionsEffectsVolume);
            CheckDlgButton(hwnd, 0x3fe, gAudioOptionsVoiceEnabled);
            CheckDlgButton(hwnd, 0x3ff, gAudioOptionsMusicEnabled);
            if (!gAudioDevice) {
                EnableWindow(GetDlgItem(hwnd, 0x3fb), 0);
                EnableWindow(GetDlgItem(hwnd, 0x3fc), 0);
                EnableWindow(GetDlgItem(hwnd, 0x3fa), 0);
                EnableWindow(GetDlgItem(hwnd, 0x3fd), 0);
                EnableWindow(GetDlgItem(hwnd, 0x3fe), 0);
                EnableWindow(GetDlgItem(hwnd, 0x3ff), 0);
                EnableWindow(GetDlgItem(hwnd, 0x403), 0);
                return 0;
            }
            break;
        }
        break;
    case 0x53:
        WinHelpA(gMainWindow, gApplicationHelpFilePath, 1, 0x66);
        return 0;
    case 0x110:
        gMusicDialogSubclassProcedure =
            SetWindowLongA(GetDlgItem(hwnd, 0x416), -4, (long)gMusicDialogOriginalWindowProcedure);
        gAudioMusicDialogState001 =
            SetWindowLongA(GetDlgItem(hwnd, 0x419), -4, (long)gMusicDialogTrackbarWindowProcedure);
        gAudioMusicDialogState001 =
            SetWindowLongA(GetDlgItem(hwnd, 0x41a), -4, (long)gMusicDialogTrackbarWindowProcedure);
        gAudioMusicDialogState001 =
            SetWindowLongA(GetDlgItem(hwnd, 0x41b), -4, (long)gMusicDialogTrackbarWindowProcedure);
        return 1;
    case 0x111:
        if ((unsigned short)(wParam >> 16))
            break;
        switch ((unsigned short)wParam) {
        case 0x3fd:
            gAudioOptionsEffectsVolume = IsDlgButtonChecked(hwnd, 0x3fd);
            if (gAudioOptionsEffectsVolume) {
                SetSoundEffectVolume(gAudioOptionsEffectsVolumeControl, 1);
                return 0;
            }
            SetSoundEffectVolume(0, 1);
            return 0;
        case 0x3fe:
            gAudioOptionsVoiceEnabled = IsDlgButtonChecked(hwnd, 0x3fe);
            if (gAudioOptionsVoiceEnabled) {
                SetVoiceVolume(gAudioOptionsVoiceVolume, 1);
                return 0;
            }
            SetVoiceVolume(0, 1);
            return 0;
        case 0x3ff:
            gAudioOptionsMusicEnabled = IsDlgButtonChecked(hwnd, 0x3ff);
            if (gAudioOptionsMusicEnabled) {
                SetMusicVolume(gAudioOptionsMusicVolume, 1);
                return 0;
            }
            SetMusicVolume(0, 1);
            return 0;
        case 0x403:
            gAudioOptionsEffectsVolume = 1;
            gAudioOptionsVoiceEnabled = 1;
            gAudioOptionsMusicEnabled = 1;
            gAudioOptionsEffectsVolumeControl = 0x64;
            gAudioOptionsVoiceVolume = 0x64;
            gAudioOptionsMusicVolume = 0x50;
            CheckDlgButton(hwnd, 0x3fd, 1);
            CheckDlgButton(hwnd, 0x3fe, 1);
            CheckDlgButton(hwnd, 0x3ff, 1);
            SendMessageA(GetDlgItem(hwnd, 0x3fb), 0x405, 1, 0);
            SendMessageA(GetDlgItem(hwnd, 0x3fc), 0x405, 1, 0);
            SendMessageA(GetDlgItem(hwnd, 0x3fa), 0x405, 1, 0x14);
            SetSoundEffectVolume(0x64, 0);
            SetVoiceVolume(0x64, 0);
            SetMusicVolume(0x50, 0);
            break;
        }
        return 0;
    case 0x115:
        volume = 100 - SendMessageA((void *)lParam, 0x400, 0, 0);
        switch (GetDlgCtrlID((void *)lParam)) {
        case 0x3fa:
            gAudioOptionsMusicVolume = volume;
            if (gAudioOptionsMusicEnabled) {
                SetMusicVolume(volume, 1);
                return 0;
            }
            break;
        case 0x3fb:
            gAudioOptionsEffectsVolumeControl = volume;
            if (gAudioOptionsEffectsVolume) {
                SetSoundEffectVolume(volume, 1);
                return 0;
            }
            break;
        case 0x3fc:
            gAudioOptionsVoiceVolume = volume;
            if (gAudioOptionsVoiceEnabled)
                SetVoiceVolume(volume, 1);
            break;
        default:
            return 0;
        }
        return 0;
    }
    return 0;
}
}
/* comdat-table */
