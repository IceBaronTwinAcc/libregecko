#include "gex/game/save.h"
#include "gex/game/settings.h"
#include "gex/platform/input_demo.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

#ifdef __ANDROID__
#include <SDL_system.h>
#endif
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif
#ifdef GEX_UWP
#include "platform/uwp/uwp_runtime.h"
#endif

namespace {

std::filesystem::path resolve_data_dir() {
#if defined(GEX_UWP)
    return gex::uwp::local_folder_path();
#elif defined(__EMSCRIPTEN__)
    return std::filesystem::path("/gex_save");
#elif defined(__ANDROID__)
    if (const char *internal = SDL_AndroidGetInternalStoragePath(); internal && internal[0] != '\0')
        return std::filesystem::path(internal);
#elif defined(_WIN32)
    if (const char *appdata = std::getenv("APPDATA"); appdata && appdata[0] != '\0')
        return std::filesystem::path(appdata) / "gex";
#elif defined(__APPLE__)
    if (const char *home = std::getenv("HOME"); home && home[0] != '\0')
        return std::filesystem::path(home) / "Library" / "Application Support" / "Gex";
#else
    if (const char *xdg = std::getenv("XDG_DATA_HOME"); xdg && xdg[0] != '\0')
        return std::filesystem::path(xdg) / "gex";
    if (const char *home = std::getenv("HOME"); home && home[0] != '\0')
        return std::filesystem::path(home) / ".local" / "share" / "gex";
#endif
    return {};
}

std::filesystem::path resolve_save_path() {
    if (const char *override_path = std::getenv("GEX_SAVE_PATH"); override_path && override_path[0] != '\0')
        return std::filesystem::path(override_path);
    const auto dir = resolve_data_dir();
    return dir.empty() ? std::filesystem::path("gex_save.bin") : (dir / "gex_save.bin");
}

std::filesystem::path resolve_settings_path() {
    if (const char *override_path = std::getenv("GEX_SETTINGS_PATH"); override_path && override_path[0] != '\0')
        return std::filesystem::path(override_path);
    const auto dir = resolve_data_dir();
    return dir.empty() ? std::filesystem::path("gex_settings.bin") : (dir / "gex_settings.bin");
}

std::filesystem::path resolve_touch_layout_path() {
    const auto dir = resolve_data_dir();
    return dir.empty() ? std::filesystem::path("touch_layout.ini") : (dir / "touch_layout.ini");
}

int read_file_bytes(const std::filesystem::path &path, void *buffer, std::size_t max_bytes, std::size_t *out_bytes) {
    if (out_bytes)
        *out_bytes = 0;
    if (!buffer || max_bytes == 0)
        return 0;

    std::FILE *fp = std::fopen(path.string().c_str(), "rb");
    if (!fp)
        return 0;

    const std::size_t got = std::fread(buffer, 1, max_bytes, fp);
    std::fclose(fp);
    if (got == 0)
        return 0;
    if (out_bytes)
        *out_bytes = got;
    return 1;
}

int write_file_bytes(const std::filesystem::path &path, const void *buffer, std::size_t bytes) {
    if (!buffer || bytes == 0)
        return 0;

    std::error_code ec;
    if (path.has_parent_path())
        std::filesystem::create_directories(path.parent_path(), ec);

    const auto tmp_path = std::filesystem::path(path.string() + ".tmp");
    std::FILE *fp = std::fopen(tmp_path.string().c_str(), "wb");
    if (!fp)
        return 0;

    const std::size_t written = std::fwrite(buffer, 1, bytes, fp);
    const int flush_rc = std::fflush(fp);
    const int close_rc = std::fclose(fp);
    if (written != bytes || flush_rc != 0 || close_rc != 0) {
        std::filesystem::remove(tmp_path, ec);
        return 0;
    }

    std::filesystem::rename(tmp_path, path, ec);
    if (ec) {
        std::filesystem::remove(path, ec);
        ec.clear();
        std::filesystem::rename(tmp_path, path, ec);
        if (ec) {
            std::filesystem::remove(tmp_path, ec);
            return 0;
        }
    }
#ifdef __EMSCRIPTEN__
    EM_ASM({
        if (typeof FS !== 'undefined' && FS.syncfs) {
            FS.syncfs(
                false, function(err) {
                    if (err)
                        console.error('GEX IDBFS sync failed:', err);
                });
        }
    });
#endif
    return 1;
}

} // namespace

extern "C" int gex_platform_save_available(void) {
    return 1;
}

extern "C" int gex_platform_save_read(void *buffer, std::size_t max_bytes, std::size_t *out_bytes) {
    if (const int result = gex::demo::storage_read(false, buffer, max_bytes, out_bytes); result >= 0)
        return result;
    return read_file_bytes(resolve_save_path(), buffer, max_bytes, out_bytes);
}

extern "C" int gex_platform_save_write(const void *buffer, std::size_t bytes) {
    if (const int result = gex::demo::storage_write(false, buffer, bytes); result >= 0)
        return result;
    return write_file_bytes(resolve_save_path(), buffer, bytes);
}

extern "C" int gex_platform_settings_read(void *buffer, std::size_t max_bytes, std::size_t *out_bytes) {
    if (const int result = gex::demo::storage_read(true, buffer, max_bytes, out_bytes); result >= 0)
        return result;
    return read_file_bytes(resolve_settings_path(), buffer, max_bytes, out_bytes);
}

extern "C" int gex_platform_settings_write(const void *buffer, std::size_t bytes) {
    if (const int result = gex::demo::storage_write(true, buffer, bytes); result >= 0)
        return result;
    return write_file_bytes(resolve_settings_path(), buffer, bytes);
}

extern "C" int gex_platform_touch_layout_read(void *buffer, std::size_t max_bytes, std::size_t *out_bytes) {
    return read_file_bytes(resolve_touch_layout_path(), buffer, max_bytes, out_bytes);
}

extern "C" int gex_platform_touch_layout_write(const void *buffer, std::size_t bytes) {
    return write_file_bytes(resolve_touch_layout_path(), buffer, bytes);
}
