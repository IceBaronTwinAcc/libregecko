#include "gex/platform/video.h"

#include <windows.h>

#include <array>
#include <cstdio>

namespace {

class WindowsWindow final : public gex::VideoWindow {
  public:
    ~WindowsWindow() override {
        if (window)
            DestroyWindow(window);
        if (registered)
            UnregisterClassA(window_class, instance);
    }

    bool open() {
        WNDCLASSA wc{};
        wc.lpfnWndProc = message;
        wc.hInstance = instance;
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.lpszClassName = window_class;
        registered = RegisterClassA(&wc) != 0;
        if (!registered)
            return false;
        constexpr DWORD style = WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
        RECT area{0, 0, width, height};
        if (!AdjustWindowRect(&area, style, FALSE))
            return false;
        window = CreateWindowExA(0, window_class, "GEX", style, CW_USEDEFAULT, CW_USEDEFAULT, area.right - area.left,
                                 area.bottom - area.top, nullptr, nullptr, instance, this);
        if (!window)
            return false;
        info.bmiHeader.biSize = sizeof(info.bmiHeader);
        info.bmiHeader.biWidth = width;
        info.bmiHeader.biHeight = -height;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        ShowWindow(window, SW_SHOWNORMAL);
        return true;
    }

    bool pump() override {
        MSG msg;
        while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT)
                return false;
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
        return window != nullptr;
    }

    bool present(gex::FrameView frame) override {
        if (!window)
            return false;
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < width; ++x)
                pixels[y * width + x] = gex::frame_rgb(frame.pixels[y * frame.pitch + x]);
        return InvalidateRect(window, nullptr, FALSE) && UpdateWindow(window) && !paint_failed;
    }

    void *native_handle() const override {
        return window;
    }

  private:
    static LRESULT CALLBACK message(HWND hwnd, UINT id, WPARAM wparam, LPARAM lparam) {
        if (id == WM_NCCREATE) {
            const auto *create = reinterpret_cast<const CREATESTRUCTA *>(lparam);
            SetWindowLongPtrA(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
        }
        auto *self = reinterpret_cast<WindowsWindow *>(GetWindowLongPtrA(hwnd, GWLP_USERDATA));
        if (self) {
            if (id == WM_SETFOCUS || id == WM_KILLFOCUS)
                self->keyboard().focus(id == WM_SETFOCUS);
            if (id == WM_KEYDOWN || id == WM_SYSKEYDOWN || id == WM_KEYUP || id == WM_SYSKEYUP)
                self->keyboard().key(static_cast<unsigned>(wparam), id == WM_KEYDOWN || id == WM_SYSKEYDOWN);
            if (id == WM_CHAR)
                self->keyboard().character(static_cast<unsigned char>(wparam));
        }
        if (self && id == WM_PAINT) {
            PAINTSTRUCT ps;
            auto dc = BeginPaint(hwnd, &ps);
            if (dc && self->info.bmiHeader.biSize) {
                const auto rows = SetDIBitsToDevice(dc, 0, 0, width, height, 0, 0, 0, height, self->pixels.data(),
                                                    &self->info, DIB_RGB_COLORS);
                self->paint_failed = rows != height;
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
        if (self && id == WM_DESTROY)
            self->window = nullptr;
        return DefWindowProcA(hwnd, id, wparam, lparam);
    }

    static constexpr auto window_class = "GexSourcePortWindow";
    HINSTANCE instance = GetModuleHandleA(nullptr);
    bool registered = false;
    bool paint_failed = false;
    HWND window = nullptr;
    BITMAPINFO info{};
    std::array<std::uint32_t, width * height> pixels{};
};

} // namespace

std::unique_ptr<gex::VideoWindow> gex::VideoWindow::create() {
    auto window = std::make_unique<WindowsWindow>();
    if (window->open())
        return window;
    std::fputs("Could not open the Win32 window for GEX\n", stderr);
    return nullptr;
}
