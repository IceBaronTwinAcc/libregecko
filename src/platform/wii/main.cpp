#include "../sdl2/input.h"

#include "gex/engine/sound_bank.h"
#include "gex/game/retail_data.h"
#include "gex/game/settings.h"

#include <fat.h>
#include <gccore.h>
#ifdef GEX_WII
#include <wiiuse/wpad.h>
#endif

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unistd.h>

extern "C" {
int GameMain(int skipIntro);
void SND_Destroy();
}

namespace {
#ifdef GEX_GAMECUBE
constexpr const char *default_asset_directory = "carda:/apps/gex/Gex";
#else
constexpr const char *default_asset_directory = "sd:/apps/gex/Gex";
#endif

void show_missing_assets(const char *directory) {
    auto *mode = VIDEO_GetPreferredMode(nullptr);
    auto *buffer = SYS_AllocateFramebuffer(mode);
    if (!buffer)
        return;
    auto *framebuffer = MEM_K0_TO_K1(buffer);
    VIDEO_ClearFrameBuffer(mode, framebuffer, COLOR_BLACK);
    console_init(framebuffer, 0, 0, mode->fbWidth, mode->xfbHeight, mode->fbWidth * 2);
    VIDEO_Configure(mode);
    VIDEO_SetNextFramebuffer(framebuffer);
    VIDEO_SetBlack(false);
    VIDEO_Flush();
    VIDEO_WaitVSync();
    std::printf("\x1b[37;1m\x1b[40m\x1b[2J");
    int columns, rows;
    CON_GetMetrics(&columns, &rows);
    const int first_row = (rows - 4) / 2 + 1;
    int index = 0;
    for (const char *line :
         {"No game assets detected.", "Please copy over the original Gex installation to", directory}) {
        const int length = static_cast<int>(std::strlen(line));
        const int column = length < columns ? (columns - length) / 2 + 1 : 1;
        const int row = first_row + index + (index > 0 ? 1 : 0);
        std::printf("\x1b[%d;%dH%s", row, column, line);
        ++index;
    }
    std::fflush(stdout);
    PAD_Init();
    bool released = false;
    while (SYS_MainLoop()) {
        PAD_ScanPads();
#ifdef GEX_WII
        WPAD_ScanPads();
#endif
        bool confirm = false;
        for (int channel = 0; channel < 4; ++channel) {
            confirm |= (PAD_ButtonsHeld(channel) & (PAD_BUTTON_A | PAD_BUTTON_START)) != 0;
#ifdef GEX_WII
            confirm |= (WPAD_ButtonsHeld(channel) &
                        (WPAD_BUTTON_A | WPAD_BUTTON_PLUS | WPAD_CLASSIC_BUTTON_A | WPAD_CLASSIC_BUTTON_PLUS)) != 0;
#endif
        }
        if (released && confirm)
            break;
        released |= !confirm;
        VIDEO_WaitVSync();
    }
    VIDEO_SetBlack(true);
    VIDEO_Flush();
    VIDEO_WaitVSync();
    std::free(buffer);
}
} // namespace

int main(int argc, char **argv) {
    SDL_SetMainReady();
    VIDEO_Init();
#ifdef GEX_WII
    WPAD_Init();
#endif

    auto window = gex::VideoWindow::create();
    if (!window)
        return 1;
    const bool storage_available = fatInitDefault();

    const char *asset_directory = nullptr;
    int skip_intro =
#ifdef GEX_GAMECUBE
        1;
#else
        0;
#endif
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--skip-intro") == 0)
            skip_intro = 1;
        else if (std::strcmp(argv[i], "--assets-dir") == 0 && i + 1 < argc)
            asset_directory = argv[++i];
        else
            return 2;
    }

    const auto load_assets = [](const char *directory) {
        const std::string exe = std::string(directory) + "/GEX.exe";
        return gex::load_retail_data_from_exe(exe.c_str()) && chdir(directory) == 0;
    };
    bool loaded = storage_available && asset_directory && load_assets(asset_directory);
    if (storage_available && !asset_directory) {
        for (const char *directory : {
#ifdef GEX_GAMECUBE
                 default_asset_directory,
                 "cardb:/apps/gex/Gex",
                 "sd2:/apps/gex/Gex",
                 "carda:/Gex",
                 "cardb:/Gex",
                 "sd2:/Gex",
#else
                 default_asset_directory,
                 "usb:/apps/gex/Gex",
                 "sd:/Gex",
                 "usb:/Gex",
#endif
             }) {
            if ((loaded = load_assets(directory)))
                break;
        }
    }
    if (!loaded) {
        std::fputs("GEX startup metadata could not be loaded from GEX.exe\n", stderr);
        window.reset();
        show_missing_assets(asset_directory ? asset_directory : default_asset_directory);
        return 1;
    }

    gex_settings_init();
    if (!gex::open_sound_bank()) {
        std::fputs("GEX sound bank failed to load; check the retail asset directory\n", stderr);
        return 1;
    }
    gex::SdlInputBackend input(window->keyboard(), true);
    if (!input.init())
        return 1;
    gex::bind_video_window(window.get());
    gex::bind_input_backend(&input);
    gex_settings_apply_video();
    const int result = GameMain(skip_intro);
    SND_Destroy();
    gex::bind_input_backend(nullptr);
    gex::bind_video_window(nullptr);
    return result;
}
