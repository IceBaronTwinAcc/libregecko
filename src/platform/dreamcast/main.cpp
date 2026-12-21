#include "dc_platform.h"

#include "gex/engine/sound_bank.h"
#include "gex/game/level_directory.h"
#include "gex/game/retail_data.h"
#include "gex/game/settings.h"
#include "gex/game/string_resources.h"
#include "gex/platform/dreamcast_video.h"
#include "gex/platform/input.h"
#include "gex/platform/renderer.h"
#include "gex/platform/video.h"

#include <dc/maple/controller.h>
#include <dc/pvr.h>
#include <dc/sound/stream.h>
#include <dc/video.h>
#include <kos.h>

#include <cstdio>

extern "C" {
int GameMain(int skipIntro);
void SND_Destroy();
}

KOS_INIT_FLAGS(INIT_DEFAULT);

namespace {
bool is_tv_cable(int cable) {
    return cable == CT_RGB || cable == CT_COMPOSITE;
}
} // namespace

bool gex::dc::supports_50hz() {
    return is_tv_cable(vid_mode->cable_type);
}

int main(int /*argc*/, char ** /*argv*/) {
    // Return cleanly to the Dreamcast BIOS menu on exit instead of jumping to a dcload stub.
    arch_set_exit_path(ARCH_EXIT_MENU);

    // Raise KOS scheduler frequency from 100 Hz to 333 Hz for smooth thread/audio wakeup (JM-14).
    thd_set_hz(333);

    const int cable = vid_check_cable();
    const bool tv = is_tv_cable(cable);
    const unsigned boot_buttons = tv ? gex::dc::startup_controller_buttons() : 0;
    gex_settings_init();
    auto &refresh_hz = gex_settings_mut()->dreamcast_refresh_hz;
    const int requested_hz = (boot_buttons & CONT_X) ? 60 : (boot_buttons & CONT_Y) ? 50 : refresh_hz;
    const bool pal = tv && requested_hz == 50;
    const int mode = pal ? DM_320x240_PAL : (cable == CT_VGA ? DM_320x240_VGA : DM_320x240_NTSC);
    vid_set_mode(mode, PM_RGB565);
    // KOS sets PVR_PM_DITHER (bit 3) for 16-bit modes; clear it so 5-bit PS1 colors don't checkerboard-dither.
    PVR_SET(PVR_FB_CFG_2, PVR_GET(PVR_FB_CFG_2) & ~8u);
    vid_border_color(0, 0, 0);

    if (requested_hz != refresh_hz && gex::dc::has_loaded_vmu_save()) {
        const int previous_hz = refresh_hz;
        refresh_hz = requested_hz;
        if (!gex_settings_save()) {
            refresh_hz = previous_hz;
            std::fputs("[GEX DC] Could not save the startup refresh rate to VMU\n", stderr);
        }
    }

    pvr_init_params_t pvr_params{};
    pvr_params.opb_sizes[PVR_LIST_OP_POLY] = PVR_BINSIZE_16; // OP
    pvr_params.opb_sizes[PVR_LIST_OP_MOD] = PVR_BINSIZE_0;   // OP_MOD
    pvr_params.opb_sizes[PVR_LIST_TR_POLY] = PVR_BINSIZE_32; // TR (overbright flash + translucent sprites)
    pvr_params.opb_sizes[PVR_LIST_TR_MOD] = PVR_BINSIZE_0;   // TR_MOD
    pvr_params.opb_sizes[PVR_LIST_PT_POLY] = PVR_BINSIZE_32; // PT (primary 2D tile/sprite list)
    pvr_params.vertex_buf_size = 1024 * 1024;
    pvr_params.dma_enabled = 0;
    pvr_params.fsaa_enabled = 0;
    pvr_params.autosort_disabled = 1; // Gex submits translucent draws in exact painter's order.
    pvr_params.opb_overflow_count = 3;

    if (pvr_init(&pvr_params) != 0) {
        std::fputs("[GEX DC] pvr_init failed\n", stderr);
        return 1;
    }

    if (snd_stream_init() != 0)
        std::fputs("[GEX DC] snd_stream_init failed; continuing without audio\n", stderr);

    gex::dc::init_vblank(pal);

    if (!gex::load_retail_data_from_exe("/cd/GEX.exe") &&
        !gex::load_retail_data_from_exe("/cd/DATA/GEX.exe")) {
        std::fputs("[GEX DC] Failed to load retail data from /cd/GEX.exe or /cd/DATA/GEX.exe\n", stderr);
        return 1;
    }

    gex_settings_apply_video();

    auto window = gex::VideoWindow::create();
    auto renderer = gex::dc::create_pvr_renderer();
    auto video_player = gex::dc::create_video_player();
    gex::dc::DreamcastInputBackend input;

    dbgio_printf("[GEX DC] Metadata loaded; opening sound bank...\n");
    if (!gex::open_sound_bank())
        dbgio_printf("[GEX DC] Sound bank failed to load; check /cd/SFX/\n");
    else
        dbgio_printf("[GEX DC] Sound bank opened OK\n");

    gex::bind_video_window(window.get());
    gex::bind_renderer(renderer.get());
    gex::bind_video_player(video_player.get());
    gex::bind_input_backend(&input);

    gex::dc::update_vmu_lcd();

    dbgio_printf("[GEX DC] Entering GameMain(0)\n");
    const int result = GameMain(0);
    dbgio_printf("[GEX DC] GameMain returned %d\n", result);

    gex::bind_input_backend(nullptr);
    gex::bind_video_player(nullptr);
    gex::bind_renderer(nullptr);
    gex::bind_video_window(nullptr);
    SND_Destroy();
    video_player.reset();
    renderer.reset();
    window.reset();
    gex::dc::shutdown_vblank();
    snd_stream_shutdown();
    pvr_shutdown();
    return result;
}
