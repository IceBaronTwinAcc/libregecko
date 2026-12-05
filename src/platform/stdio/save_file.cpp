#include "gex/game/save.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

namespace {

std::filesystem::path resolve_save_path() {
    if (const char *override_path = std::getenv("GEX_SAVE_PATH"); override_path && override_path[0] != '\0')
        return std::filesystem::path(override_path);
#if defined(_WIN32)
    if (const char *appdata = std::getenv("APPDATA"); appdata && appdata[0] != '\0')
        return std::filesystem::path(appdata) / "gex" / "gex_save.bin";
#else
    if (const char *xdg = std::getenv("XDG_DATA_HOME"); xdg && xdg[0] != '\0')
        return std::filesystem::path(xdg) / "gex" / "gex_save.bin";
    if (const char *home = std::getenv("HOME"); home && home[0] != '\0')
        return std::filesystem::path(home) / ".local" / "share" / "gex" / "gex_save.bin";
#endif
    return std::filesystem::path("gex_save.bin");
}

} // namespace

extern "C" int gex_platform_save_available(void) {
    return 1;
}

extern "C" int gex_platform_save_read(void *buffer, std::size_t max_bytes, std::size_t *out_bytes) {
    if (out_bytes)
        *out_bytes = 0;
    if (!buffer || max_bytes == 0)
        return 0;

    const auto path = resolve_save_path();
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

extern "C" int gex_platform_save_write(const void *buffer, std::size_t bytes) {
    if (!buffer || bytes == 0)
        return 0;

    const auto path = resolve_save_path();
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
    return 1;
}
