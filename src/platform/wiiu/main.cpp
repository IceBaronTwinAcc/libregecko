#include "gex/engine/sound_bank.h"
#include "gex/game/retail_data.h"
#include "gex/game/settings.h"
#include "gex/platform/video.h"

#include <SDL.h>
#include <coreinit/cache.h>
#include <coreinit/memdefaultheap.h>
#include <coreinit/screen.h>
#include <padscore/kpad.h>
#include <proc_ui/procui.h>
#include <vpad/input.h>
#include <whb/proc.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <unistd.h>

extern "C" {
int GameMain(int skipIntro);
void SND_Destroy();
}

namespace {
constexpr const char *default_asset_directory = "/vol/external01/wiiu/apps/gex/Gex";

struct MissingAssetsDisplay {
    struct Screen {
        OSScreenID id;
        int width, height;
        void *buffer{};
        uint32_t size{};
    };
    Screen screens[2]{{SCREEN_TV, 1280, 720}, {SCREEN_DRC, 854, 480}};
    bool foreground = false;

    MissingAssetsDisplay() {
        WHBProcInit();
        OSScreenInit();
        for (auto &screen : screens) {
            screen.size = OSScreenGetBufferSizeEx(screen.id);
            screen.buffer = MEMAllocFromDefaultHeapEx(screen.size, 0x100);
            if (!screen.buffer) {
                OSScreenShutdown();
                return;
            }
            std::memset(screen.buffer, 0, screen.size);
            DCFlushRange(screen.buffer, screen.size);
        }
        ProcUIRegisterCallback(PROCUI_CALLBACK_ACQUIRE, acquire, this, 100);
        ProcUIRegisterCallback(PROCUI_CALLBACK_RELEASE, release, this, 100);
        acquire(this);
    }

    ~MissingAssetsDisplay() {
        ProcUIClearCallbacks();
        if (foreground)
            OSScreenShutdown();
        for (auto &screen : screens)
            if (screen.buffer)
                MEMFreeToDefaultHeap(screen.buffer);
        WHBProcShutdown();
    }

    static uint32_t acquire(void *context) {
        auto &display = *static_cast<MissingAssetsDisplay *>(context);
        for (auto &screen : display.screens) {
            OSScreenSetBufferEx(screen.id, screen.buffer);
            OSScreenEnableEx(screen.id, TRUE);
        }
        display.foreground = true;
        return 0;
    }

    static uint32_t release(void *context) {
        auto &display = *static_cast<MissingAssetsDisplay *>(context);
        for (auto &screen : display.screens)
            OSScreenEnableEx(screen.id, FALSE);
        display.foreground = false;
        return 0;
    }

    void draw(const char *directory) const {
        for (const auto &screen : screens) {
            OSScreenClearBufferEx(screen.id, 0);
            // OSScreen uses a 16x24 font on its fixed-size TV and GamePad surfaces.
            const int columns = screen.width / 16;
            const int first_row = (screen.height / 24 - 4) / 2;
            int index = 0;
            for (const char *line :
                 {"No game assets detected.", "Please copy over the original Gex installation to", directory}) {
                const int length = static_cast<int>(std::strlen(line));
                const int column = length < columns ? (columns - length) / 2 : 0;
                OSScreenPutFontEx(screen.id, column, first_row + index + (index > 0 ? 1 : 0), line);
                ++index;
            }
            DCFlushRange(screen.buffer, screen.size);
            OSScreenFlipBuffersEx(screen.id);
        }
    }
};

void show_missing_assets(const char *directory) {
    MissingAssetsDisplay display;
    if (!display.foreground)
        return;
    KPADInit();
    WPADEnableURCC(TRUE);
    bool released = false;
    bool confirm_buttons[5]{};
    while (WHBProcIsRunning()) {
        if (!display.foreground)
            continue;
        display.draw(directory);
        VPADStatus gamepad{};
        VPADReadError error;
        if (VPADRead(VPAD_CHAN_0, &gamepad, 1, &error) > 0 && error == VPAD_READ_SUCCESS)
            confirm_buttons[0] = (gamepad.hold & (VPAD_BUTTON_A | VPAD_BUTTON_PLUS)) != 0;
        else if (error == VPAD_READ_INVALID_CONTROLLER)
            confirm_buttons[0] = false;
        for (int channel = 0; channel < 4; ++channel) {
            KPADStatus controller{};
            KPADError controller_error;
            if (KPADReadEx(static_cast<KPADChan>(channel), &controller, 1, &controller_error) <= 0 ||
                controller_error != KPAD_ERROR_OK) {
                if (controller_error == KPAD_ERROR_INVALID_CONTROLLER)
                    confirm_buttons[channel + 1] = false;
                continue;
            }
            auto &confirm = confirm_buttons[channel + 1];
            confirm = (controller.hold & (WPAD_BUTTON_A | WPAD_BUTTON_PLUS)) != 0;
            if (controller.extensionType == WPAD_EXT_CLASSIC)
                confirm |= (controller.classic.hold & (WPAD_CLASSIC_BUTTON_A | WPAD_CLASSIC_BUTTON_PLUS)) != 0;
            else if (controller.extensionType == WPAD_EXT_PRO_CONTROLLER)
                confirm |= (controller.pro.hold & (WPAD_PRO_BUTTON_A | WPAD_PRO_BUTTON_PLUS)) != 0;
        }
        bool confirm = false;
        for (bool held : confirm_buttons)
            confirm |= held;
        if (released && confirm)
            break;
        released |= !confirm;
    }
    KPADShutdown();
}
} // namespace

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
        for (const char *directory : {default_asset_directory, "/vol/external01/Gex"}) {
            if ((loaded = load_assets(directory)))
                break;
        }
    }
    if (!loaded) {
        std::fputs("GEX startup metadata could not be loaded from GEX.exe\n", stderr);
        show_missing_assets(asset_directory ? asset_directory : default_asset_directory);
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
