#include "gex/game/level_directory.h"
#include "gex/engine/sound_bank.h"
#include "gex/game/string_resources.h"
#include "gex/platform/video.h"

#include <cstdio>
#include <cstring>

extern "C" {
int GameMain(int skipIntro);
void SND_Destroy();
}

int main(int argc, char **argv) {
    int skip_intro = 0;
    int arg_index = 1;
    if (argc == 6 && std::strcmp(argv[1], "--skip-intro") == 0) {
        skip_intro = 1;
        arg_index = 2;
    } else if (argc != 5) {
        std::fputs("Run gex_desktop [--skip-intro] STRINGS LEVEL_DIRECTORY DEMO_SEQUENCE SOUND_SIZES "
                   "from the retail asset directory.\n",
                   stderr);
        return 2;
    }
    if (!gex::load_retail_strings(argv[arg_index]) || !gex::load_retail_level_data(argv[arg_index + 1]) ||
        !gex::load_retail_demo_sequence(argv[arg_index + 2]) || !gex::load_retail_sound_sizes(argv[arg_index + 3])) {
        std::fputs("GEX startup metadata could not be loaded\n", stderr);
        return 1;
    }

    auto window = gex::VideoWindow::create();
    if (!window)
        return 1;
    if (!gex::open_sound_bank()) {
        std::fputs("GEX sound bank failed to load; check the retail asset directory\n", stderr);
        return 1;
    }
    gex::bind_video_window(window.get());
    const int result = GameMain(skip_intro);
    gex::bind_video_window(nullptr);
    SND_Destroy();
    return result;
}
