#include "gex/engine/sound_bank.h"
#include "gex/game/level_directory.h"
#include "gex/game/retail_data.h"
#include "gex/game/settings.h"
#include "gex/game/string_resources.h"
#include "gex/platform/asset_setup.h"
#include "gex/platform/video.h"
#include "gex/platform/input_demo.h"
#include "gex/engine/render_api.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#if defined(__ANDROID__)
#include <SDL.h>
#include <SDL_main.h>
#include <android/log.h>
#elif defined(_WIN32)
#include <windows.h>
#include <SDL_main.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#elif defined(__linux__)
#include <unistd.h>
#endif

extern "C" {
int GameMain(int skipIntro);
void SND_Destroy();
}

namespace {

int fold_ascii(unsigned char ch) {
    return ch >= 'A' && ch <= 'Z' ? ch + ('a' - 'A') : ch;
}

bool equal_folded(const std::string &left, const std::string &right) {
    return left.size() == right.size() && std::equal(left.begin(), left.end(), right.begin(), [](char a, char b) {
               return fold_ascii(static_cast<unsigned char>(a)) == fold_ascii(static_cast<unsigned char>(b));
           });
}

#ifndef __ANDROID__
std::filesystem::path get_executable_dir(const char *argv0) {
    std::error_code ec;
#if defined(_WIN32)
    std::vector<wchar_t> buf(MAX_PATH);
    for (;;) {
        const DWORD len = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
        if (len == 0)
            break;
        if (len < buf.size())
            return std::filesystem::path(buf.data(), buf.data() + len).parent_path();
        buf.resize(buf.size() * 2);
    }
#elif defined(__APPLE__)
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    if (size > 0) {
        std::vector<char> buf(size);
        if (_NSGetExecutablePath(buf.data(), &size) == 0) {
            const auto p = std::filesystem::weakly_canonical(std::filesystem::path(buf.data()), ec);
            if (!ec && !p.empty())
                return p.parent_path();
            return std::filesystem::path(buf.data()).parent_path();
        }
    }
#elif defined(__linux__)
    std::vector<char> buf(4096);
    const ssize_t len = readlink("/proc/self/exe", buf.data(), buf.size() - 1);
    if (len > 0) {
        buf[static_cast<std::size_t>(len)] = '\0';
        return std::filesystem::path(buf.data()).parent_path();
    }
#endif
    if (argv0 && *argv0) {
        const auto p = std::filesystem::weakly_canonical(std::filesystem::path(argv0), ec);
        if (!ec && !p.empty())
            return p.parent_path();
    }
    return std::filesystem::current_path(ec);
}
#endif

std::filesystem::path find_entry_case_insensitive(const std::filesystem::path &dir, const std::string &target,
                                                  bool want_directory) {
    std::error_code ec;
    const auto direct = dir / target;
    const auto direct_status = std::filesystem::status(direct, ec);
    if (!ec && (want_directory ? std::filesystem::is_directory(direct_status)
                               : std::filesystem::is_regular_file(direct_status))) {
        return direct;
    }

    ec.clear();
    std::filesystem::directory_iterator it(dir, ec);
    if (ec)
        return {};
    for (const std::filesystem::directory_iterator end; it != end; it.increment(ec)) {
        if (ec)
            return {};
        const auto name = it->path().filename().string();
        if (!equal_folded(name, target))
            continue;
        std::error_code status_ec;
        const auto st = std::filesystem::status(it->path(), status_ec);
        if (!status_ec && (want_directory ? std::filesystem::is_directory(st) : std::filesystem::is_regular_file(st))) {
            return it->path();
        }
    }
    return {};
}

#if !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
std::filesystem::path get_user_data_asset_dir() {
#if defined(_WIN32)
    if (const char *appdata = std::getenv("APPDATA"); appdata && appdata[0] != '\0')
        return std::filesystem::path(appdata) / "gex" / "Gex";
#elif defined(__APPLE__)
    if (const char *home = std::getenv("HOME"); home && home[0] != '\0')
        return std::filesystem::path(home) / "Library" / "Application Support" / "Gex" / "Gex";
#else
    if (const char *xdg = std::getenv("XDG_DATA_HOME"); xdg && xdg[0] != '\0')
        return std::filesystem::path(xdg) / "gex" / "Gex";
    if (const char *home = std::getenv("HOME"); home && home[0] != '\0')
        return std::filesystem::path(home) / ".local" / "share" / "gex" / "Gex";
#endif
    return {};
}

std::filesystem::path default_asset_placement_dir(const std::filesystem::path &exe_dir) {
    if (const auto user_dir = get_user_data_asset_dir(); !user_dir.empty())
        return user_dir;
    return exe_dir / "Gex";
}
#endif

void print_usage(const char *program) {
    std::fprintf(stderr,
                 "Usage: %s [--skip-intro] [--assets-dir DIR]\n"
                 "       %s [--skip-intro] STRINGS LEVEL_DIRECTORY DEMO_SEQUENCE SOUND_SIZES\n"
                 "\n"
                 "By default, assets and retail metadata (GEX.exe) are loaded from <exe_dir>/Gex.\n",
                 program, program);
}

} // namespace

int main(int argc, char **argv) {
    int skip_intro = 0;
    const char *record_demo = nullptr;
    const char *replay_demo = nullptr;
    std::filesystem::path assets_dir_arg;
    std::vector<const char *> positional;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--skip-intro") == 0) {
            skip_intro = 1;
        } else if (std::strcmp(argv[i], "--record-demo") == 0 || std::strcmp(argv[i], "--replay-demo") == 0) {
            if (i + 1 >= argc)
                return 2;
            auto &path = std::strcmp(argv[i], "--record-demo") == 0 ? record_demo : replay_demo;
            path = argv[++i];
        } else if (std::strcmp(argv[i], "--assets-dir") == 0) {
            if (i + 1 >= argc) {
                std::fputs("--assets-dir requires a directory path\n", stderr);
                return 2;
            }
            assets_dir_arg = argv[++i];
        } else if (std::strcmp(argv[i], "--help") == 0 || std::strcmp(argv[i], "-h") == 0) {
            print_usage(argv[0]);
            return 0;
#ifdef __APPLE__
        } else if (std::strncmp(argv[i], "-psn_", 5) == 0) {
            continue;
#endif
        } else {
            positional.push_back(argv[i]);
        }
    }

    if (!positional.empty() && positional.size() != 4) {
        print_usage(argv[0]);
        return 2;
    }

    if (record_demo && replay_demo)
        return 2;
    if ((record_demo && !gex::demo::start_recording(record_demo, skip_intro != 0)) ||
        (replay_demo && !gex::demo::start_playback(replay_demo))) {
        std::fputs("Input demo initialization failed\n", stderr);
        return 1;
    }
    struct DemoCleanup {
        ~DemoCleanup() {
            gex::demo::finish();
        }
    } demo_cleanup;
    if (replay_demo) {
        skip_intro = gex::demo::skip_intro();
        const auto width = std::to_string(gex::demo::width());
#ifdef _WIN32
        _putenv_s("GEX_WIDTH", width.c_str());
#else
        setenv("GEX_WIDTH", width.c_str(), 1);
#endif
    }
#ifdef __ANDROID__
    if (record_demo)
        __android_log_print(ANDROID_LOG_INFO, "GexDemo", "Recording input demo: %s", record_demo);
#endif

    if (positional.size() == 4) {
        if (!assets_dir_arg.empty()) {
            std::error_code ec;
            std::filesystem::current_path(assets_dir_arg, ec);
            if (ec) {
                std::fprintf(stderr, "Could not open asset directory '%s': %s\n", assets_dir_arg.string().c_str(),
                             ec.message().c_str());
                return 1;
            }
        }
        if (!gex::load_retail_strings(positional[0]) || !gex::load_retail_level_data(positional[1]) ||
            !gex::load_retail_demo_sequence(positional[2]) || !gex::load_retail_sound_sizes(positional[3])) {
            std::fputs("GEX startup metadata could not be loaded\n", stderr);
            return 1;
        }
    } else {
        std::filesystem::path asset_dir;
        if (!assets_dir_arg.empty()) {
            asset_dir = assets_dir_arg;
        } else {
#ifdef __ANDROID__
            const char *internal = SDL_AndroidGetInternalStoragePath();
            if (internal && internal[0] != '\0') {
                const std::filesystem::path base(internal);
                asset_dir = find_entry_case_insensitive(base, "Gex", true);
                if (asset_dir.empty())
                    asset_dir = base / "Gex";
            }
#else
            const auto exe_dir = get_executable_dir(argc > 0 ? argv[0] : nullptr);
            std::vector<std::filesystem::path> candidates;
            if (auto p = find_entry_case_insensitive(exe_dir, "Gex", true); !p.empty())
                candidates.push_back(std::move(p));
#ifdef __APPLE__
            if (auto p = find_entry_case_insensitive(exe_dir / ".." / "Resources", "Gex", true); !p.empty())
                candidates.push_back(std::move(p));
            if (auto p = find_entry_case_insensitive(exe_dir / ".." / ".." / "..", "Gex", true); !p.empty())
                candidates.push_back(std::move(p));
#endif
#ifndef __EMSCRIPTEN__
            if (const auto user_dir = get_user_data_asset_dir(); !user_dir.empty()) {
                if (auto p = find_entry_case_insensitive(user_dir.parent_path(), "Gex", true); !p.empty())
                    candidates.push_back(std::move(p));
            }
#endif

            for (const auto &candidate : candidates) {
                if (gex::has_required_assets(candidate)) {
                    asset_dir = candidate;
                    break;
                }
            }

            if (asset_dir.empty()) {
#ifndef __EMSCRIPTEN__
                const auto dest_dir = default_asset_placement_dir(exe_dir);
                std::string setup_error;
                if (!gex::run_interactive_asset_setup(dest_dir, &setup_error)) {
                    if (!setup_error.empty())
                        std::fprintf(stderr, "%s\n", setup_error.c_str());
                    return 1;
                }
                asset_dir = dest_dir;
#else
                asset_dir = exe_dir / "Gex";
#endif
            }
#endif
        }

        std::error_code ec;
        asset_dir = std::filesystem::absolute(asset_dir, ec);
        if (ec || !std::filesystem::is_directory(asset_dir, ec)) {
            std::fprintf(stderr,
                         "Asset directory not found: %s\n"
                         "Place the retail Gex assets (including GEX.exe) there or pass --assets-dir DIR.\n",
                         asset_dir.string().c_str());
            return 1;
        }

        const auto exe_path = find_entry_case_insensitive(asset_dir, "GEX.exe", false);
        if (exe_path.empty()) {
            std::fprintf(stderr, "Retail GEX.exe not found in asset directory: %s\n", asset_dir.string().c_str());
            return 1;
        }

        std::filesystem::current_path(asset_dir, ec);
        if (ec) {
            std::fprintf(stderr, "Could not switch to asset directory '%s': %s\n", asset_dir.string().c_str(),
                         ec.message().c_str());
            return 1;
        }

        if (!gex::load_retail_data_from_exe(exe_path.string().c_str())) {
            std::fputs("GEX startup metadata could not be loaded from GEX.exe\n", stderr);
            return 1;
        }
    }

    gex_settings_init();

    auto window = gex::VideoWindow::create();
    if (!window)
        return 1;
    if (record_demo && !gex::demo::set_recording_width(gGraphicsFramebufferWidth))
        return 1;
    if (replay_demo)
        gex_renderer_set_viewport_width(gex::demo::width());
    if (!gex::open_sound_bank()) {
        std::fputs("GEX sound bank failed to load; check the retail asset directory\n", stderr);
        return 1;
    }
    gex::bind_video_window(window.get());
#ifdef __ANDROID__
    gex_settings_apply_controls();
#endif
    const int result = GameMain(skip_intro);
    gex::bind_video_window(nullptr);
    SND_Destroy();
    const bool demo_ok = gex::demo::finish();
#ifdef __ANDROID__
    if (record_demo)
        __android_log_print(ANDROID_LOG_INFO, "GexDemo", "Input demo finalized: %s", demo_ok ? "PASS" : "FAIL");
#endif
    return demo_ok ? result : 1;
}
