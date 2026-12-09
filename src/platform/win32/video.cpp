#include "gex/platform/video.h"
#include "../xinput_gamepad.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

class WindowsWindow final : public gex::VideoWindow {
  public:
    gex::InputFrame read_actions(bool sample_primary) override {
        auto frame = gex::VideoWindow::read_actions(sample_primary);
        gamepad.merge(sample_primary, frame);
        return frame;
    }

    bool gamepad_skip_pressed() override {
        return keyboard().focused() && gamepad.skip_pressed();
    }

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
        window = CreateWindowExA(0, window_class, "Gex", style, CW_USEDEFAULT, CW_USEDEFAULT, area.right - area.left,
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
        presenting_rgb = false;
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < width; ++x)
                pixels[y * width + x] = gex::frame_rgb(frame.pixels[y * frame.pitch + x]);
        return InvalidateRect(window, nullptr, FALSE) && UpdateWindow(window) && !paint_failed;
    }

    bool present_rgb(gex::RgbFrameView frame) override {
        if (!window || !frame.pixels || frame.width <= 0 || frame.height <= 0 || frame.pitch_bytes <= 0)
            return false;
        rgb_width = frame.width;
        rgb_height = frame.height;
        rgb_pixels.resize(static_cast<std::size_t>(rgb_width) * static_cast<std::size_t>(rgb_height));
        const auto *src = reinterpret_cast<const std::uint8_t *>(frame.pixels);
        const std::size_t row_bytes = static_cast<std::size_t>(rgb_width) * sizeof(std::uint32_t);
        for (int y = 0; y < rgb_height; ++y) {
            std::memcpy(rgb_pixels.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(rgb_width),
                        src + static_cast<std::size_t>(y) * static_cast<std::size_t>(frame.pitch_bytes), row_bytes);
        }
        rgb_info = {};
        rgb_info.bmiHeader.biSize = sizeof(rgb_info.bmiHeader);
        rgb_info.bmiHeader.biWidth = rgb_width;
        rgb_info.bmiHeader.biHeight = -rgb_height;
        rgb_info.bmiHeader.biPlanes = 1;
        rgb_info.bmiHeader.biBitCount = 32;
        rgb_info.bmiHeader.biCompression = BI_RGB;
        presenting_rgb = true;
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
            if (dc && self->presenting_rgb && self->rgb_info.bmiHeader.biSize && !self->rgb_pixels.empty()) {
                SetStretchBltMode(dc, COLORONCOLOR);
                const auto rows = StretchDIBits(dc, 0, 0, width, height, 0, 0, self->rgb_width, self->rgb_height,
                                                self->rgb_pixels.data(), &self->rgb_info, DIB_RGB_COLORS, SRCCOPY);
                self->paint_failed = rows != self->rgb_height;
            } else if (dc && self->info.bmiHeader.biSize) {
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
    bool presenting_rgb = false;
    HWND window = nullptr;
    gex::XInputGamepad gamepad;
    BITMAPINFO info{};
    BITMAPINFO rgb_info{};
    int rgb_width = 0;
    int rgb_height = 0;
    std::array<std::uint32_t, width * height> pixels{};
    std::vector<std::uint32_t> rgb_pixels;
};

} // namespace

std::unique_ptr<gex::VideoWindow> gex::VideoWindow::create() {
    auto window = std::make_unique<WindowsWindow>();
    if (window->open())
        return window;
    std::fputs("Could not open the Win32 window for GEX\n", stderr);
    return nullptr;
}
