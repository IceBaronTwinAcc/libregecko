#include "gex/engine/sound_bank.h"
#include "gex/game/retail_data.h"
#include "gex/game/settings.h"
#include "gex/platform/video.h"

#include <SDL.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <unistd.h>

extern "C" {
int GameMain(int skipIntro);
void SND_Destroy();
}

int main(int argc, char **argv) {
    const char *asset_directory = nullptr;
    int skip_intro = 0;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--skip-intro") == 0)
            skip_intro = 1;
        else if (std::strcmp(argv[i], "--assets-dir") == 0 && i + 1 < argc)
            asset_directory = argv[++i];
        else
            return 2;
    }

    // wut mounts the SD card through its default fs: device before main.
    const auto load_assets = [](const char *directory) {
        const std::string exe = std::string(directory) + "/GEX.exe";
        return gex::load_retail_data_from_exe(exe.c_str()) && chdir(directory) == 0;
    };
    bool loaded = asset_directory && load_assets(asset_directory);
    if (!asset_directory) {
        for (const char *directory : {"/vol/external01/wiiu/apps/gex/Gex", "/vol/external01/Gex"}) {
            if ((loaded = load_assets(directory)))
                break;
        }
    }
    if (!loaded) {
        std::fputs("GEX startup metadata could not be loaded from GEX.exe\n", stderr);
        return 1;
    }

    gex_settings_init();
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS, "1");
    auto window = gex::VideoWindow::create();
    if (!window)
        return 1;
    if (!gex::open_sound_bank()) {
        std::fputs("GEX sound bank failed to load; check the retail asset directory\n", stderr);
        return 1;
    }
    gex::bind_video_window(window.get());
    gex_settings_apply_video();
    const int result = GameMain(skip_intro);
    SND_Destroy();
    gex::bind_video_window(nullptr);
    SDL_TLSCleanup();
    window.reset();
    SDL_Quit();
    return result;
}
