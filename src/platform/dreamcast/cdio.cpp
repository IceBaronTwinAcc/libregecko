#include "gex/platform/fs.h"

#include <kos/dbgio.h>
#include <kos/fs.h>
#include <kos/mutex.h>

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <string>

namespace {

constexpr std::size_t kCacheSlotCount = 2;
constexpr std::size_t kCacheSlotBytes = 131072u; // 128 KB (64 CD sectors) per slot
constexpr std::size_t kSectorMask = 2047u;
constexpr std::size_t kMaxOpenFiles = 16;

struct OpenFileState {
    file_t fd{FILEHND_INVALID};
    std::int64_t logical_pos{0};
    std::int64_t hw_pos{0};
    std::int64_t total_size{-1};
};

struct ReadCacheSlot {
    file_t fd{FILEHND_INVALID};
    std::int64_t start{0};
    std::size_t len{0};
    std::uint32_t last_use{0};
    alignas(32) std::uint8_t buf[kCacheSlotBytes]{};
};

mutex_t s_cdio_mutex = MUTEX_INITIALIZER;
OpenFileState s_files[kMaxOpenFiles]{};
ReadCacheSlot s_cache[kCacheSlotCount]{};
std::uint32_t s_cache_tick = 0;

struct CdioLock {
    CdioLock() {
        mutex_lock(&s_cdio_mutex);
    }
    ~CdioLock() {
        mutex_unlock(&s_cdio_mutex);
    }
};

OpenFileState *find_file_state(file_t fd) {
    for (auto &f : s_files) {
        if (f.fd == fd)
            return &f;
    }
    return nullptr;
}

OpenFileState *alloc_file_state(file_t fd) {
    if (auto *existing = find_file_state(fd))
        return existing;
    for (auto &f : s_files) {
        if (f.fd == FILEHND_INVALID) {
            f.fd = fd;
            f.logical_pos = 0;
            f.hw_pos = 0;
            f.total_size = fs_total(fd);
            return &f;
        }
    }
    return nullptr;
}

void release_file_state(file_t fd) {
    for (auto &f : s_files) {
        if (f.fd == fd) {
            f.fd = FILEHND_INVALID;
            f.logical_pos = 0;
            f.hw_pos = 0;
            f.total_size = -1;
        }
    }
    for (auto &slot : s_cache) {
        if (slot.fd == fd) {
            slot.fd = FILEHND_INVALID;
            slot.len = 0;
        }
    }
}

bool ensure_hw_pos(OpenFileState *st, file_t fd, std::int64_t target) {
    if (st && st->hw_pos == target)
        return true;
    if (fs_seek(fd, static_cast<off_t>(target), SEEK_SET) < 0)
        return false;
    if (st)
        st->hw_pos = target;
    return true;
}

ReadCacheSlot *find_cache_hit(file_t fd, std::int64_t pos) {
    for (auto &slot : s_cache) {
        if (slot.fd == fd && slot.len > 0 && pos >= slot.start &&
            pos < slot.start + static_cast<std::int64_t>(slot.len)) {
            slot.last_use = ++s_cache_tick;
            return &slot;
        }
    }
    return nullptr;
}

ReadCacheSlot *pick_cache_slot(file_t fd) {
    // Reuse an existing slot belonging to this fd if possible (sequential read-ahead).
    for (auto &slot : s_cache) {
        if (slot.fd == fd)
            return &slot;
    }
    // Otherwise pick an empty or LRU slot.
    ReadCacheSlot *best = &s_cache[0];
    for (auto &slot : s_cache) {
        if (slot.fd == FILEHND_INVALID)
            return &slot;
        if (slot.last_use < best->last_use)
            best = &slot;
    }
    return best;
}

std::string normalize_dc_path(const char *path) {
    std::string out(path);
    std::replace(out.begin(), out.end(), '\\', '/');
    while (out.size() >= 2 && out[0] == '.' && out[1] == '/')
        out.erase(0, 2);
    if (!out.empty() && out[0] == '/')
        return out;
    return "/cd/" + out;
}

bool equals_ci(const char *a, const char *b) {
    while (*a && *b) {
        if (std::toupper(static_cast<unsigned char>(*a)) != std::toupper(static_cast<unsigned char>(*b)))
            return false;
        ++a;
        ++b;
    }
    return *a == '\0' && *b == '\0';
}

file_t open_case_insensitive(const std::string &path) {
    file_t fd = fs_open(path.c_str(), O_RDONLY);
    if (fd != FILEHND_INVALID)
        return fd;

    // Try uppercase (ISO9660 standard) and lowercase before falling back to O_DIR scan.
    std::string upper = path;
    for (std::size_t i = 4; i < upper.size(); ++i)
        upper[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(upper[i])));
    if (upper != path) {
        fd = fs_open(upper.c_str(), O_RDONLY);
        if (fd != FILEHND_INVALID)
            return fd;
    }

    std::string lower = path;
    for (std::size_t i = 4; i < lower.size(); ++i)
        lower[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(lower[i])));
    if (lower != path && lower != upper) {
        fd = fs_open(lower.c_str(), O_RDONLY);
        if (fd != FILEHND_INVALID)
            return fd;
    }

    // Walk every component from /cd case-insensitively (handles mixed case under Joliet).
    if (path.size() <= 4 || path.compare(0, 4, "/cd/") != 0)
        return FILEHND_INVALID;

    std::string resolved = "/cd";
    std::size_t pos = 4;
    while (pos < path.size()) {
        std::size_t next = path.find('/', pos);
        if (next == std::string::npos)
            next = path.size();
        const std::string part = path.substr(pos, next - pos);
        pos = (next < path.size()) ? next + 1 : next;
        if (part.empty() || part == ".")
            continue;

        file_t dir = fs_open(resolved.c_str(), O_RDONLY | O_DIR);
        if (dir == FILEHND_INVALID)
            return FILEHND_INVALID;
        std::string matched;
        while (const dirent_t *ent = fs_readdir(dir)) {
            if (equals_ci(ent->name, part.c_str())) {
                matched = ent->name;
                break;
            }
        }
        fs_close(dir);
        if (matched.empty())
            return FILEHND_INVALID;
        resolved += "/";
        resolved += matched;
    }
    return fs_open(resolved.c_str(), O_RDONLY);
}

inline void *fd_to_handle(file_t fd) {
    return reinterpret_cast<void *>(static_cast<std::uintptr_t>(fd + 1));
}

inline file_t handle_to_fd(void *handle) {
    if (!handle)
        return FILEHND_INVALID;
    return static_cast<file_t>(reinterpret_cast<std::uintptr_t>(handle) - 1);
}

} // namespace

void *gex_cdio_open(const char *path) {
    if (!path || !*path) {
        errno = EINVAL;
        return nullptr;
    }
    const std::string norm = normalize_dc_path(path);
    const CdioLock lock;
    const file_t fd = open_case_insensitive(norm);
    if (fd == FILEHND_INVALID) {
        dbgio_printf("[GEX DC] cdio_open FAILED: '%s' -> '%s'\n", path, norm.c_str());
        return nullptr;
    }
    alloc_file_state(fd);
    return fd_to_handle(fd);
}

bool gex_cdio_read(void *handle, void *data, std::uint32_t size, std::uint32_t *count) {
    if (!count)
        return false;
    *count = 0;
    const file_t fd = handle_to_fd(handle);
    if (fd == FILEHND_INVALID || (!data && size))
        return false;
    if (!size)
        return true;

    const CdioLock lock;
    OpenFileState *st = alloc_file_state(fd);
    std::int64_t pos = st ? st->logical_pos : static_cast<std::int64_t>(fs_tell(fd));
    std::uint8_t *dst = static_cast<std::uint8_t *>(data);
    std::uint32_t remaining = size;

    while (remaining > 0) {
        if (ReadCacheSlot *hit = find_cache_hit(fd, pos)) {
            const std::size_t offset_in_slot = static_cast<std::size_t>(pos - hit->start);
            const std::size_t avail = hit->len - offset_in_slot;
            const std::size_t take = std::min<std::size_t>(remaining, avail);
            std::memcpy(dst, hit->buf + offset_in_slot, take);
            dst += take;
            pos += static_cast<std::int64_t>(take);
            remaining -= static_cast<std::uint32_t>(take);
            *count += static_cast<std::uint32_t>(take);
            continue;
        }

        // Large 32-byte-aligned reads (>= 128 KB) bypass the cache and DMA straight into caller RAM.
        const bool dst_aligned = (reinterpret_cast<std::uintptr_t>(dst) & 31u) == 0;
        if (dst_aligned && remaining >= kCacheSlotBytes) {
            if (!ensure_hw_pos(st, fd, pos))
                return false;
            const std::uint32_t chunk = (remaining > kCacheSlotBytes) ? static_cast<std::uint32_t>(kCacheSlotBytes)
                                                                      : remaining;
            const ssize_t got = fs_read(fd, dst, chunk);
            if (got < 0) {
                dbgio_printf("[GEX DC] cdio_read ERROR fd=%d got=%d\n", static_cast<int>(fd), static_cast<int>(got));
                return false;
            }
            if (got == 0)
                break;
            dst += got;
            pos += got;
            if (st)
                st->hw_pos = pos;
            remaining -= static_cast<std::uint32_t>(got);
            *count += static_cast<std::uint32_t>(got);
            continue;
        }

        // Refill a 128 KB sector-aligned cache slot via multi-sector GD-ROM DMA.
        const std::int64_t fetch_start = pos & ~static_cast<std::int64_t>(kSectorMask);
        if (!ensure_hw_pos(st, fd, fetch_start))
            return false;
        ReadCacheSlot *slot = pick_cache_slot(fd);
        const ssize_t got = fs_read(fd, slot->buf, kCacheSlotBytes);
        if (got < 0) {
            slot->fd = FILEHND_INVALID;
            slot->len = 0;
            dbgio_printf("[GEX DC] cdio_read ERROR fd=%d got=%d\n", static_cast<int>(fd), static_cast<int>(got));
            return false;
        }
        if (got == 0) {
            slot->fd = FILEHND_INVALID;
            slot->len = 0;
            break;
        }
        slot->fd = fd;
        slot->start = fetch_start;
        slot->len = static_cast<std::size_t>(got);
        slot->last_use = ++s_cache_tick;
        if (st)
            st->hw_pos = fetch_start + got;

        if (pos >= fetch_start + got)
            break;
    }

    if (st)
        st->logical_pos = pos;
    return true;
}

bool gex_cdio_seek(void *handle, std::int64_t distance, AssetOrigin origin) {
    const file_t fd = handle_to_fd(handle);
    if (fd == FILEHND_INVALID)
        return false;
    const CdioLock lock;
    OpenFileState *st = alloc_file_state(fd);
    if (st) {
        std::int64_t target = 0;
        switch (origin) {
        case AssetOrigin::Begin:
            target = distance;
            break;
        case AssetOrigin::Current:
            target = st->logical_pos + distance;
            break;
        case AssetOrigin::End:
            if (st->total_size < 0)
                st->total_size = fs_total(fd);
            if (st->total_size < 0)
                return false;
            target = st->total_size + distance;
            break;
        default:
            return false;
        }
        if (target < 0)
            return false;
        st->logical_pos = target;
        return true;
    }
    int whence = SEEK_SET;
    switch (origin) {
    case AssetOrigin::Begin:
        whence = SEEK_SET;
        break;
    case AssetOrigin::Current:
        whence = SEEK_CUR;
        break;
    case AssetOrigin::End:
        whence = SEEK_END;
        break;
    default:
        return false;
    }
    return fs_seek(fd, static_cast<off_t>(distance), whence) >= 0;
}

bool gex_cdio_size(void *handle, std::uint32_t *size) {
    const file_t fd = handle_to_fd(handle);
    if (fd == FILEHND_INVALID || !size)
        return false;
    const CdioLock lock;
    OpenFileState *st = find_file_state(fd);
    if (st && st->total_size >= 0) {
        *size = static_cast<std::uint32_t>(st->total_size);
        return true;
    }
    const ssize_t total = fs_total(fd);
    if (total < 0)
        return false;
    if (st)
        st->total_size = total;
    *size = static_cast<std::uint32_t>(total);
    return true;
}

bool gex_cdio_close(void *handle) {
    const file_t fd = handle_to_fd(handle);
    if (fd == FILEHND_INVALID)
        return false;
    const CdioLock lock;
    release_file_state(fd);
    return fs_close(fd) == 0;
}

void gex_cdio_debug(const char *text) {
    if (text)
        dbgio_printf("%s", text);
}
