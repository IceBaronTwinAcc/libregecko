#include "gex/platform/fs.h"
#include "gex/platform/memory.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#ifdef __DREAMCAST__
#include <cstring>
#include <malloc.h>
#endif

int gex_cdio_format_path(char *path, const char *format, ...) {
    std::va_list args;
    va_start(args, format);
    const auto length = std::vsnprintf(path, 256, format, args);
    va_end(args);
    if (length < 0 || length >= 256) {
        std::fputs("GEX asset path exceeds the recovered loader's buffer\n", stderr);
        path[0] = '\0';
        return -1;
    }
    return length;
}

void *gex_allocate(std::size_t size, bool zero) {
    const auto bytes = size ? size : 1;
#ifdef __DREAMCAST__
    // Align >= 2 KB allocations to 32 bytes so KOS GD-ROM DMA can read directly into them.
    if (bytes >= 2048u) {
        void *ptr = memalign(32u, bytes);
        if (ptr && zero)
            std::memset(ptr, 0, bytes);
        return ptr;
    }
#endif
    return zero ? std::calloc(1, bytes) : std::malloc(bytes);
}

void gex_deallocate(void *memory) {
    std::free(memory);
}
