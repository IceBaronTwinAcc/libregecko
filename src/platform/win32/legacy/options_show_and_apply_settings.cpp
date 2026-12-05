#include "gex/types.h"
#include "gex/engine/audio_api.h"

typedef struct PROPSHEETPAGE {
    unsigned long dwSize;
    unsigned long dwFlags;
    void *hInstance;
    const char *pszTemplate;
    const char *pszIcon;
    const char *pszTitle;
    int(GEX_WINAPI *pfnDlgProc)(void *, unsigned int, unsigned int, long);
    long lParam;
    void *pfnCallback;
    unsigned int *pcRefParent;
} PROPSHEETPAGE;
typedef struct PROPSHEETHEADER {
    unsigned long dwSize;
    unsigned long dwFlags;
    void *hwndParent;
    void *hInstance;
    const char *pszIcon;
    const char *pszCaption;
    unsigned int nPages;
    unsigned int nStartPage;
    PROPSHEETPAGE *ppsp;
    void *pfnCallback;
} PROPSHEETHEADER;
typedef struct JOYCAPS {
    unsigned short wMid;
    unsigned short wPid;
    char szPname[32];
    unsigned int wXmin;
    unsigned int wXmax;
    unsigned int wYmin;
    unsigned int wYmax;
    char rest[0x160];
} JOYCAPS;
extern "C" {
GEX_WINIMPORT int GEX_WINAPI PropertySheetA(PROPSHEETHEADER *);
GEX_WINIMPORT unsigned int GEX_WINAPI joyGetDevCapsA(unsigned int, JOYCAPS *, unsigned int);
extern int gPlayerJoystickOptionsState001;
extern int gAudioEffectsEnabledOption, gAudioVoiceEnabledOption, gAudioMusicEnabledOption,
    gPlayerJoystickOptionsState002;
extern int gMenuOptionsShowApplySettingsStateFlagSlot3;
extern int gMenuOptionsShowApplySettingsStateValue, gMenuOptionsShowApplySettingsStateValueSlot2,
    gMenuOptionsShowApplySettingsStateValueSlot3, gMenuOptionsShowApplySettingsStateValueSlot4,
    gPlayerInputJoystickOptionsDialogProcTable, gMenuOptionsShowApplySettingsStateValueSlot5,
    gMenuOptionsShowApplySettingsStateFlag, gMenuOptionsShowApplySettingsStateValueSlot6,
    gMenuOptionsShowApplySettingsStateFlagSlot2;
extern void *gApplicationInstanceHandle;
extern void *gMainWindowHandle;
extern char gOptionsPageTemplateInput[], gOptionsPageTemplateAudio[], gOptionsPageTemplateGeneral[],
    gOptionsPageTemplateVideo[], gOptionsPropertySheetCaption[];
extern unsigned int gJoystickXAxisCenter, gJoystickYAxisCenter, gJoystickXAxisDeadzone, gJoystickYAxisDeadzone;
int GEX_WINAPI WindowSizeDialogProc(void *, unsigned int, unsigned int, long);
int GEX_WINAPI MusicDialogProc(void *, unsigned int, unsigned int, long);
int GEX_WINAPI InputDialogProc(void *, unsigned int, unsigned int, long);
int GEX_WINAPI input_joystick_options_dialog_proc(void *, unsigned int, unsigned int, long);
void window_resize_for_client_area(int, int);
void video_apply_display_mode(int);
void SetSoundEffectVolume(int, int);
void SetVoiceVolume(int, int);
void SetMusicVolume(int, int);
int options_show_and_apply_settings(int startPage) {
    PROPSHEETHEADER psh;
    PROPSHEETPAGE psp[4];
    JOYCAPS caps;
    int result;
    gMenuOptionsShowApplySettingsStateFlag = 0;
    gMenuOptionsShowApplySettingsStateFlagSlot3 = 0;
    gMenuOptionsShowApplySettingsStateFlagSlot2 = 0;
    gMenuOptionsShowApplySettingsStateValue = gAudioEffectsEnabledOption;
    gMenuOptionsShowApplySettingsStateValueSlot5 = gAudioVoiceEnabledOption;
    gMenuOptionsShowApplySettingsStateValueSlot3 = gAudioMusicEnabledOption;
    gMenuOptionsShowApplySettingsStateValueSlot6 = gAudioSoundEffectsVolume;
    gMenuOptionsShowApplySettingsStateValueSlot2 = gAudioVoiceVolume;
    gMenuOptionsShowApplySettingsStateValueSlot4 = gAudioMusicVolume;
    gPlayerInputJoystickOptionsDialogProcTable = gPlayerJoystickOptionsState002;
    psp[0].dwSize = 0x28;
    psp[0].dwFlags = 0x28;
    psp[0].hInstance = gApplicationInstanceHandle;
    psp[0].pszTemplate = (const char *)0x6f;
    psp[0].pszIcon = 0;
    psp[0].pfnDlgProc = WindowSizeDialogProc;
    psp[0].pszTitle = gOptionsPageTemplateInput;
    psp[0].lParam = 0;
    psp[1].dwSize = 0x28;
    psp[1].dwFlags = 0x28;
    psp[1].hInstance = gApplicationInstanceHandle;
    psp[1].pszTemplate = (const char *)0x6e;
    psp[1].pszIcon = 0;
    psp[1].pfnDlgProc = MusicDialogProc;
    psp[1].pszTitle = gOptionsPageTemplateAudio;
    psp[1].lParam = 0;
    psp[2].dwSize = 0x28;
    psp[2].dwFlags = 0x28;
    psp[2].hInstance = gApplicationInstanceHandle;
    psp[2].pszTemplate = (const char *)0x71;
    psp[2].pszIcon = 0;
    psp[2].pfnDlgProc = input_joystick_options_dialog_proc;
    psp[2].pszTitle = gOptionsPageTemplateGeneral;
    psp[2].lParam = 0;
    psp[3].dwSize = 0x28;
    psp[3].dwFlags = 0x28;
    psp[3].hInstance = gApplicationInstanceHandle;
    psp[3].pszTemplate = (const char *)0x70;
    psp[3].pszIcon = 0;
    psp[3].pfnDlgProc = InputDialogProc;
    psp[3].pszTitle = gOptionsPageTemplateVideo;
    psp[3].lParam = 0;
    psh.dwSize = 0x28;
    psh.dwFlags = 0x288;
    psh.hwndParent = gMainWindowHandle;
    psh.hInstance = gApplicationInstanceHandle;
    psh.pszIcon = 0;
    psh.ppsp = psp;
    psh.pszCaption = gOptionsPropertySheetCaption;
    psh.nPages = 4;
    psh.nStartPage = startPage;
    result = PropertySheetA(&psh);
    if (gMenuOptionsShowApplySettingsStateFlagSlot2 == 1 && gMenuOptionsShowApplySettingsStateFlagSlot3 != 1)
        window_resize_for_client_area(0x140, 0xe0);
    if (gMenuOptionsShowApplySettingsStateFlagSlot2 == 2 && gMenuOptionsShowApplySettingsStateFlagSlot3 != 2)
        window_resize_for_client_area(0x280, 0x1c0);
    if (gMenuOptionsShowApplySettingsStateFlagSlot2 == 3 && gMenuOptionsShowApplySettingsStateFlagSlot3 != 3) {
        if (gGameIsPaused)
            video_apply_display_mode(2);
        else
            video_apply_display_mode(1);
    }
    gAudioEffectsEnabledOption = gMenuOptionsShowApplySettingsStateValue;
    gAudioVoiceEnabledOption = gMenuOptionsShowApplySettingsStateValueSlot5;
    gAudioMusicEnabledOption = gMenuOptionsShowApplySettingsStateValueSlot3;
    gAudioSoundEffectsVolume = gMenuOptionsShowApplySettingsStateValueSlot6;
    gAudioVoiceVolume = gMenuOptionsShowApplySettingsStateValueSlot2;
    gAudioMusicVolume = gMenuOptionsShowApplySettingsStateValueSlot4;
    gPlayerJoystickOptionsState002 = gPlayerInputJoystickOptionsDialogProcTable;
    if (gPlayerJoystickOptionsState001) {
        joyGetDevCapsA(gPlayerJoystickOptionsState002, &caps, 0x194);
        gJoystickXAxisCenter = (caps.wXmax - caps.wXmin) / 2;
        gJoystickYAxisCenter = (caps.wYmax - caps.wYmin) / 2;
        gJoystickXAxisDeadzone = (caps.wXmax - caps.wXmin) / 5;
        gJoystickYAxisDeadzone = (caps.wYmax - caps.wXmin) / 5;
    }
    if (gAudioEffectsEnabledOption)
        SetSoundEffectVolume(gAudioSoundEffectsVolume, 0);
    else
        SetSoundEffectVolume(0, 0);
    if (gAudioVoiceEnabledOption)
        SetVoiceVolume(gAudioVoiceVolume, 0);
    else
        SetVoiceVolume(0, 0);
    if (gAudioMusicEnabledOption)
        SetMusicVolume(gAudioMusicVolume, 0);
    else
        SetMusicVolume(0, 0);
    return result;
}
}
#include "gex/types.h"
