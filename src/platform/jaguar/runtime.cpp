#include "cartridge.h"
#include "texture_memory.h"
#include "runtime_bounds.h"
#include "gex/platform/fs.h"
#include "gex/platform/timer.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/time.h>

extern "C" {
extern char _end[];
volatile std::uint32_t jaguar_log_position, jaguar_heap_peak, jaguar_failure;
char jaguar_log[16384];
void *__dso_handle = &__dso_handle;
volatile int jaguar_exit_status;
}

namespace {
struct File {
    gex::jaguar::RomFile view;
    std::uint32_t position{};
};
File files[24];
std::uintptr_t heap_end;

File *file_for(int fd) {
    return fd >= 3 && fd < 27 && files[fd - 3].view.data ? files + fd - 3 : nullptr;
}

gex::AssetMemoryView mapped_asset(void *handle) {
    const auto *file = file_for(static_cast<int>(reinterpret_cast<std::uintptr_t>(handle)));
    return file ? gex::AssetMemoryView{file->view.data, file->view.size} : gex::AssetMemoryView{};
}
} // namespace

extern "C" int _open(const char *path, int flags, ...) {
    if ((flags & O_ACCMODE) != O_RDONLY || (flags & (O_CREAT | O_TRUNC | O_APPEND))) {
        errno = EROFS;
        return -1;
    }
    const auto view = gex::jaguar::cartridge().find(path);
    if (!view.data) {
        errno = ENOENT;
        return -1;
    }
    for (int i = 0; i < 24; ++i)
        if (!files[i].view.data) {
            files[i] = {view, 0};
            return i + 3;
        }
    errno = EMFILE;
    return -1;
}

extern "C" int _close(int fd) {
    auto *file = file_for(fd);
    if (!file) {
        errno = EBADF;
        return -1;
    }
    *file = {};
    return 0;
}

extern "C" int _read(int fd, void *buffer, unsigned size) {
    auto *file = file_for(fd);
    if (!file) {
        errno = EBADF;
        return -1;
    }
    const auto remaining = file->view.size - file->position;
    if (size > remaining)
        size = remaining;
    if (size) {
        gex::jaguar::rom_reads().remember(buffer, file->view.data + file->position, size);
        std::memcpy(buffer, file->view.data + file->position, size);
    }
    file->position += size;
    return static_cast<int>(size);
}

extern "C" long _lseek(int fd, long offset, int origin) {
    auto *file = file_for(fd);
    if (!file) {
        errno = EBADF;
        return -1;
    }
    const auto kind = origin == SEEK_SET   ? AssetOrigin::Begin
                      : origin == SEEK_CUR ? AssetOrigin::Current
                      : origin == SEEK_END ? AssetOrigin::End
                                           : static_cast<AssetOrigin>(-1);
    std::uint32_t position;
    if (!gex::jaguar::seek_position(file->position, file->view.size, offset, kind, position)) {
        errno = EINVAL;
        return -1;
    }
    file->position = static_cast<std::uint32_t>(position);
    return static_cast<long>(position);
}

extern "C" int _write(int fd, const void *buffer, unsigned size) {
    if (fd != 1 && fd != 2) {
        errno = EROFS;
        return -1;
    }
    const auto *text = static_cast<const char *>(buffer);
    for (unsigned i = 0; i < size; ++i)
        jaguar_log[jaguar_log_position++ % sizeof(jaguar_log)] = text[i];
    return static_cast<int>(size);
}

extern "C" int _fstat(int fd, struct stat *status) {
    std::memset(status, 0, sizeof(*status));
    if (fd == 1 || fd == 2) {
        status->st_mode = S_IFCHR;
        return 0;
    }
    if (const auto *file = file_for(fd)) {
        status->st_mode = S_IFREG | S_IRUSR;
        status->st_size = file->view.size;
        return 0;
    }
    errno = EBADF;
    return -1;
}

extern "C" int _isatty(int fd) {
    return fd == 1 || fd == 2;
}
extern "C" int _getpid() {
    return 1;
}
extern "C" int _kill(int, int) {
    errno = EINVAL;
    return -1;
}

extern "C" void *_sbrk(std::ptrdiff_t increment) {
    const auto floor = (reinterpret_cast<std::uintptr_t>(_end) + 7u) & ~std::uintptr_t(7);
    if (!heap_end)
        heap_end = floor;
    const auto start = heap_end;
    constexpr std::uintptr_t limit = 0x200000 - 16384;
    std::uintptr_t next;
    if (!gex::jaguar::move_heap_break(heap_end, floor, limit, increment, next)) {
        jaguar_failure = 0x100;
        errno = ENOMEM;
        return reinterpret_cast<void *>(-1);
    }
    heap_end = next;
    if (heap_end > jaguar_heap_peak)
        jaguar_heap_peak = heap_end;
    return reinterpret_cast<void *>(start);
}

extern "C" int _gettimeofday(struct timeval *tv, void *) {
    const auto now = gex_milliseconds();
    tv->tv_sec = now / 1000;
    tv->tv_usec = (now % 1000) * 1000;
    return 0;
}

extern "C" {
__typeof(_open) open __attribute__((alias("_open")));
__typeof(_close) close __attribute__((alias("_close")));
__typeof(_read) read __attribute__((alias("_read")));
__typeof(_write) write __attribute__((alias("_write")));
__typeof(_lseek) lseek __attribute__((alias("_lseek")));
__typeof(_fstat) fstat __attribute__((alias("_fstat")));
__typeof(_isatty) isatty __attribute__((alias("_isatty")));
__typeof(_getpid) getpid __attribute__((alias("_getpid")));
__typeof(_kill) kill __attribute__((alias("_kill")));
__typeof(_sbrk) sbrk __attribute__((alias("_sbrk")));
__typeof(_gettimeofday) gettimeofday __attribute__((alias("_gettimeofday")));

[[noreturn]] void _exit(int status) {
    jaguar_exit_status = status;
    for (;;)
        asm volatile("stop #0x2700" ::: "memory");
}
}

void *gex_cdio_open(const char *path) {
    const auto fd = _open(path, O_RDONLY);
    if (fd < 0) {
        std::fprintf(stderr, "Jaguar missing asset: %s\n", path);
        return nullptr;
    }
    return reinterpret_cast<void *>(static_cast<std::uintptr_t>(fd));
}
bool gex_cdio_close(void *handle) {
    return _close(static_cast<int>(reinterpret_cast<std::uintptr_t>(handle))) == 0;
}
bool gex_cdio_read(void *handle, void *buffer, std::uint32_t size, std::uint32_t *count) {
    if (!count || (!buffer && size))
        return false;
    const auto result = _read(static_cast<int>(reinterpret_cast<std::uintptr_t>(handle)), buffer, size);
    *count = result < 0 ? 0 : static_cast<std::uint32_t>(result);
    return result >= 0;
}
bool gex_cdio_size(void *handle, std::uint32_t *size) {
    const auto *file = file_for(static_cast<int>(reinterpret_cast<std::uintptr_t>(handle)));
    if (!file || !size)
        return false;
    *size = file->view.size;
    return true;
}
bool gex_cdio_seek(void *handle, std::int64_t distance, AssetOrigin origin) {
    auto *file = file_for(static_cast<int>(reinterpret_cast<std::uintptr_t>(handle)));
    if (!file)
        return false;
    return gex::jaguar::seek_position(file->position, file->view.size, distance, origin, file->position);
}
void gex_cdio_debug(const char *text) {
    std::fputs(text, stderr);
}

extern "C" bool jaguar_mount_assets() {
    if (!gex::jaguar::cartridge().mount(reinterpret_cast<const void *>(0x8b0000), 0x550000))
        return false;
    gex::jaguar::rom_reads().map(reinterpret_cast<const void *>(0x800000), 0x600000);
    gex::bind_asset_memory_mapper(mapped_asset);
    return true;
}
