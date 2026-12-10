#include "gex/game/settings.h"
#include "gex/platform/video.h"

#include <windows.h>
#include <tlhelp32.h>

#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int thread_count() {
    const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snapshot == INVALID_HANDLE_VALUE)
        return -1;
    THREADENTRY32 entry{};
    entry.dwSize = sizeof(entry);
    int count = 0;
    if (Thread32First(snapshot, &entry)) {
        do {
            if (entry.th32OwnerProcessID == GetCurrentProcessId())
                ++count;
            entry.dwSize = sizeof(entry);
        } while (Thread32Next(snapshot, &entry));
    }
    CloseHandle(snapshot);
    return count > 0 ? count : -1;
}

int fail(const char *message) {
    std::fprintf(stderr, "%s\n", message);
    return 1;
}

} // namespace

int main(int argc, char **argv) {
    const bool single_cpu = argc == 2 && std::strcmp(argv[1], "--single-cpu") == 0;
    const HANDLE process = GetCurrentProcess();
    DWORD_PTR allowed = 0, system = 0;
    if (!GetProcessAffinityMask(process, &allowed, &system) || allowed == 0)
        return fail("Could not read process CPU affinity");
    if (single_cpu) {
        if (!SetProcessAffinityMask(process, allowed & (~allowed + 1)))
            return fail("Could not restrict the process to one CPU");
    } else if ((allowed & (allowed - 1)) == 0) {
        return 77;
    }

    auto *settings = gex_settings_mut();
    settings->output_mode = GEX_OUTPUT_WINDOWED;
    settings->aspect_ratio = GEX_ASPECT_ORIGINAL;
    settings->windowed_scale = 1;
    settings->vsync = 0;
    settings->scaling_filter = GEX_SCALING_NEAREST;
    settings->upscale_filter = GEX_UPSCALE_NONE;
    settings->deband = 0;
    auto window = gex::VideoWindow::create();
    if (!window)
        return fail("Could not open the SDL2 window");

    constexpr int w = gex::VideoWindow::width, h = gex::VideoWindow::height;
    std::vector<std::uint16_t> pixels(w * h);
    for (std::size_t i = 0; i < pixels.size(); ++i)
        pixels[i] = static_cast<std::uint16_t>((i * 193) & 0x7fff);
    const gex::FrameView frame{pixels.data(), w, w};
    if (!window->present(frame))
        return fail("Could not present the unfiltered SDL2 frame");
    const int initial = thread_count();
    if (initial < 0)
        return fail("Could not count Windows threads");

    window->set_deband(1);
    window->set_upscale_filter(GEX_UPSCALE_XBRZ);
    const int expected = initial + (single_cpu ? 0 : 1);
    for (int i = 0; i < 3; ++i) {
        if (!window->present(frame))
            return fail("Could not present the filtered SDL2 frame");
        const int actual = thread_count();
        if (actual != expected) {
            std::fprintf(stderr, "Expected %d Windows threads after filtering, got %d\n", expected, actual);
            return 1;
        }
    }
    return 0;
}
