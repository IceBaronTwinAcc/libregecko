#include "uwp_runtime.h"

#include "gex/engine/sound_bank.h"
#include "gex/game/retail_data.h"
#include "gex/game/settings.h"
#include "gex/platform/video.h"

#include <SDL.h>
#include <SDL_main.h>

#include <filesystem>
#include <system_error>

extern "C" {
int GameMain(int skipIntro);
void SND_Destroy();
}

int main(int, char **) {
    struct RuntimeGuard {
        RuntimeGuard() {
            gex::uwp::initialize_runtime();
        }
        ~RuntimeGuard() {
            gex::uwp::shutdown_runtime();
        }
    } runtime;
    SDL_SetHintWithPriority(SDL_HINT_WINRT_HANDLE_BACK_BUTTON, "1", SDL_HINT_OVERRIDE);
    const auto assets_dir = gex::uwp::run_asset_setup();
    if (assets_dir.empty() || gex::uwp::window_closed())
        return 0;

    std::error_code ec;
    std::filesystem::current_path(assets_dir, ec);
    if (ec) {
        gex::uwp::show_message_dialog(L"Gex", L"Could not open the Gex asset directory.", false);
        return 1;
    }
    const auto exe_path = assets_dir / "GEX.exe";
    if (!gex::load_retail_data_from_exe(exe_path.string().c_str())) {
        gex::uwp::show_message_dialog(L"Gex", L"Failed to load GEX.exe from the selected folder.", false);
        return 1;
    }
    gex_settings_init();
    auto window = gex::VideoWindow::create();
    if (!window)
        return 1;
    if (!gex::open_sound_bank()) {
        gex::uwp::show_message_dialog(L"Gex", L"Gex sound bank failed to load.", false);
        return 1;
    }
    gex::bind_video_window(window.get());
    gex_settings_apply_all();
    GameMain(0);
    gex::bind_video_window(nullptr);
    SND_Destroy();
    return 0;
}
