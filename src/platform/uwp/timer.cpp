#include "gex/platform/timer.h"

#include <windows.h>

std::uint32_t gex_milliseconds() {
    return static_cast<std::uint32_t>(GetTickCount64());
}

std::uint32_t gex_worker_milliseconds() {
    return static_cast<std::uint32_t>(GetTickCount64());
}

void gex_sleep(std::uint32_t milliseconds) {
    Sleep(milliseconds);
}

void gex_debug_break() {
    __debugbreak();
}

// Static libc++'s thread.cpp references __imp_GetActiveProcessorCount inside
// std::thread::hardware_concurrency(), which is not exported by windowsapp.lib.
// Provide a UWP-compliant implementation via GetNativeSystemInfo.
namespace {
DWORD WINAPI uwp_get_active_processor_count(WORD) {
    SYSTEM_INFO info{};
    GetNativeSystemInfo(&info);
    return info.dwNumberOfProcessors ? info.dwNumberOfProcessors : 1;
}
} // namespace

extern "C" {
DWORD(WINAPI *__imp_GetActiveProcessorCount)(WORD) = &uwp_get_active_processor_count;
}
