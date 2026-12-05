#include "gex/platform/fs.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>

#include <sys/stat.h>

#ifdef _WIN32
#include <io.h>
#endif

namespace {

int fold_ascii(unsigned char ch) {
    return ch >= 'A' && ch <= 'Z' ? ch + ('a' - 'A') : ch;
}

bool equal_folded(const std::string &left, const std::string &right) {
    return left.size() == right.size() && std::equal(left.begin(), left.end(), right.begin(), [](char a, char b) {
               return fold_ascii(static_cast<unsigned char>(a)) == fold_ascii(static_cast<unsigned char>(b));
           });
}

std::FILE *open_regular_file(const std::filesystem::path &path) {
    std::error_code error;
    const auto status = std::filesystem::status(path, error);
    if (!std::filesystem::is_regular_file(status)) {
        errno = error ? error.default_error_condition().value() : EINVAL;
        if (std::filesystem::is_directory(status))
            errno = EISDIR;
        return nullptr;
    }
#ifdef _WIN32
    return _wfopen(path.c_str(), L"rb");
#else
    return std::fopen(path.c_str(), "rb");
#endif
}

std::FILE *open_asset(const std::string &path) {
    const std::filesystem::path asset_path(path);
    auto *file = open_regular_file(asset_path);
    if (file || errno != ENOENT)
        return file;
    const auto parent = asset_path.parent_path().empty() ? std::filesystem::path(".") : asset_path.parent_path();
    const auto leaf = asset_path.filename().string();
    if (leaf.empty())
        return nullptr;
    std::error_code error;
    std::filesystem::directory_iterator entry(parent, error);
    if (error) {
        errno = error.default_error_condition().value();
        return nullptr;
    }

    std::string match;
    bool ambiguous = false;
    const std::filesystem::directory_iterator end;
    while (entry != end) {
        const auto name = entry->path().filename().string();
        if (equal_folded(leaf, name)) {
            if (!match.empty()) {
                ambiguous = true;
                break;
            }
            match = name;
        }
        entry.increment(error);
        if (error) {
            errno = error.default_error_condition().value();
            return nullptr;
        }
    }
    if (match.empty() || ambiguous) {
        errno = ambiguous ? EEXIST : ENOENT;
        if (ambiguous)
            std::fprintf(stderr, "%s: ambiguous asset filename casing\n", path.c_str());
        return nullptr;
    }
    return open_regular_file(parent / match);
}

bool seek_file(std::FILE *file, std::int64_t position) {
#ifdef _WIN32
    return _fseeki64(file, position, SEEK_SET) == 0;
#else
    static_assert(sizeof(off_t) >= sizeof(position), "Asset seeks require large-file support");
    return fseeko(file, static_cast<off_t>(position), SEEK_SET) == 0;
#endif
}

std::int64_t tell_file(std::FILE *file) {
#ifdef _WIN32
    return _ftelli64(file);
#else
    const auto position = ftello(file);
    return position < 0 ? -1 : static_cast<std::int64_t>(position);
#endif
}

std::int64_t file_size(std::FILE *file) {
#ifdef _WIN32
    struct _stat64 status{};
    return _fstat64(_fileno(file), &status) == 0 ? status.st_size : -1;
#else
    struct stat status{};
    return fstat(fileno(file), &status) == 0 ? status.st_size : -1;
#endif
}

} // namespace

void *gex_cdio_open(const char *path) {
    if (!path || !*path) {
        errno = EINVAL;
        return nullptr;
    }
    std::string native(path);
    std::replace(native.begin(), native.end(), '\\', '/');
    return open_asset(native);
}

bool gex_cdio_read(void *handle, void *data, std::uint32_t size, std::uint32_t *count) {
    if (!count)
        return false;
    *count = 0;
    if (!handle || (!data && size))
        return false;
    if (!size)
        return true;
    auto *file = static_cast<std::FILE *>(handle);
    std::clearerr(file);
    *count = static_cast<std::uint32_t>(std::fread(data, 1, size, file));
    return !std::ferror(file);
}

bool gex_cdio_seek(void *handle, std::int64_t distance, AssetOrigin origin) {
    if (!handle)
        return false;
    auto *file = static_cast<std::FILE *>(handle);
    std::int64_t base;
    switch (origin) {
    case AssetOrigin::Begin:
        base = 0;
        break;
    case AssetOrigin::Current:
        base = tell_file(file);
        break;
    case AssetOrigin::End:
        base = file_size(file);
        break;
    default:
        return false;
    }
    if (base < 0 || distance < -base || distance >= static_cast<std::int64_t>(UINT32_MAX) - base)
        return false;
    return seek_file(file, base + distance);
}

bool gex_cdio_size(void *handle, std::uint32_t *size) {
    if (!handle || !size)
        return false;
    const auto end = file_size(static_cast<std::FILE *>(handle));
    if (end < 0 || end >= UINT32_MAX)
        return false;
    *size = static_cast<std::uint32_t>(end);
    return true;
}

bool gex_cdio_close(void *handle) {
    if (!handle) {
        std::fputs("GEX asset close: invalid handle\n", stderr);
        return false;
    }
    if (std::fclose(static_cast<std::FILE *>(handle)) == 0)
        return true;
    std::perror("GEX asset close");
    return false;
}

void gex_cdio_debug(const char *text) {
    std::fputs(text, stderr);
}
