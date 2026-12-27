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
#include <cstring>
#include <string>
#include <unistd.h>

extern "C" {
int GameMain(int skipIntro);
void SND_Destroy();
}

int main(int argc, char **argv) {
    SDL_SetMainReady();
    VIDEO_Init();
#ifdef GEX_WII
    WPAD_Init();
#endif

    auto window = gex::VideoWindow::create();
    if (!window || !fatInitDefault())
        return 1;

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
    bool loaded = asset_directory && load_assets(asset_directory);
    if (!asset_directory) {
        for (const char *directory : {
#ifdef GEX_GAMECUBE
                 "carda:/apps/gex/Gex",
                 "cardb:/apps/gex/Gex",
                 "sd2:/apps/gex/Gex",
                 "carda:/Gex",
                 "cardb:/Gex",
                 "sd2:/Gex",
#else
                 "sd:/apps/gex/Gex",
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
