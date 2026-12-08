#include <windows.h>
#include "gex/platform/fs.h"
#include "gex/platform/memory.h"
#include "gex/platform/timer.h"

extern "C" void *gMainWindowHandle;

void *gex_cdio_open(const char *path) {
    const auto file =
        CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    return file == INVALID_HANDLE_VALUE ? nullptr : file;
}

bool gex_cdio_read(void *handle, void *data, uint32_t size, uint32_t *count) {
    DWORD read = 0;
    const bool success = ReadFile(handle, data, size, &read, nullptr) != 0;
    *count = read;
    return success;
}

bool gex_cdio_seek(void *handle, int64_t distance, AssetOrigin origin) {
    DWORD mode;
    switch (origin) {
    case AssetOrigin::Begin:
        mode = FILE_BEGIN;
        break;
    case AssetOrigin::Current:
        mode = FILE_CURRENT;
        break;
    case AssetOrigin::End:
        mode = FILE_END;
        break;
    default:
        return false;
    }
    LARGE_INTEGER offset{}, position{};
    offset.QuadPart = distance;
    return SetFilePointerEx(handle, offset, &position, mode) && position.QuadPart >= 0 &&
           position.QuadPart < UINT32_MAX;
}

bool gex_cdio_size(void *handle, uint32_t *size) {
    LARGE_INTEGER bytes{};
    if (!GetFileSizeEx(handle, &bytes) || bytes.QuadPart < 0 || bytes.QuadPart >= UINT32_MAX)
        return false;
    *size = static_cast<uint32_t>(bytes.QuadPart);
    return true;
}

bool gex_cdio_close(void *handle) {
    return CloseHandle(handle) != 0;
}

void gex_cdio_debug(const char *text) {
    OutputDebugStringA(text);
}
void gex_debug_break() {
    DebugBreak();
}

extern "C" bool gex_platform_show_error_dialog(int type, const char *text) {
    const unsigned style = type == 1   ? MB_RETRYCANCEL | MB_ICONERROR
                           : type == 0 ? MB_OK | MB_ICONWARNING
                                       : MB_OK | MB_ICONERROR;
    const int choice = MessageBoxA(static_cast<HWND>(gMainWindowHandle), text, "Gex", style);
    return type == 1 && choice == IDRETRY;
}
