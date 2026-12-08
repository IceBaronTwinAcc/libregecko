#pragma once

#include <windows.h>
#include <roapi.h>
#include <winstring.h>
#include <asyncinfo.h>
#ifndef ____FIReference_1_boolean_INTERFACE_DEFINED__
#define ____FIReference_1_boolean_INTERFACE_DEFINED__
#endif
#include <windows.applicationmodel.core.h>
#include <windows.foundation.h>
#include <windows.storage.h>
#include <windows.ui.core.h>

#include <filesystem>
#include <string>
#include <utility>

namespace gex::uwp {

template <typename T>
class ComPtr {
  public:
    ComPtr() = default;
    explicit ComPtr(T *p) : ptr_(p) {}
    ComPtr(const ComPtr &other) : ptr_(other.ptr_) {
        if (ptr_)
            ptr_->AddRef();
    }
    ComPtr(ComPtr &&other) noexcept : ptr_(other.ptr_) {
        other.ptr_ = nullptr;
    }
    ~ComPtr() {
        reset();
    }
    ComPtr &operator=(const ComPtr &other) {
        if (this != &other) {
            reset();
            ptr_ = other.ptr_;
            if (ptr_)
                ptr_->AddRef();
        }
        return *this;
    }
    ComPtr &operator=(ComPtr &&other) noexcept {
        if (this != &other) {
            reset();
            ptr_ = other.ptr_;
            other.ptr_ = nullptr;
        }
        return *this;
    }
    void reset(T *p = nullptr) {
        if (ptr_)
            ptr_->Release();
        ptr_ = p;
    }
    T *get() const {
        return ptr_;
    }
    T *operator->() const {
        return ptr_;
    }
    T **put() {
        reset();
        return &ptr_;
    }
    void **put_void() {
        reset();
        return reinterpret_cast<void **>(&ptr_);
    }
    explicit operator bool() const {
        return ptr_ != nullptr;
    }

  private:
    T *ptr_{};
};

class HString {
  public:
    HString() = default;
    explicit HString(const wchar_t *str) {
        if (str)
            WindowsCreateString(str, static_cast<UINT32>(wcslen(str)), &value_);
    }
    explicit HString(const std::wstring &str) {
        WindowsCreateString(str.c_str(), static_cast<UINT32>(str.size()), &value_);
    }
    HString(const HString &) = delete;
    HString &operator=(const HString &) = delete;
    HString(HString &&other) noexcept : value_(other.value_) {
        other.value_ = nullptr;
    }
    ~HString() {
        reset();
    }
    void reset() {
        if (value_) {
            WindowsDeleteString(value_);
            value_ = nullptr;
        }
    }
    HSTRING get() const {
        return value_;
    }
    HSTRING *put() {
        reset();
        return &value_;
    }
    std::wstring to_wstring() const {
        if (!value_)
            return {};
        UINT32 len = 0;
        const wchar_t *raw = WindowsGetStringRawBuffer(value_, &len);
        return raw ? std::wstring(raw, len) : std::wstring{};
    }

  private:
    HSTRING value_{};
};

inline std::string wide_to_utf8(const std::wstring &w) {
    if (w.empty())
        return {};
    int needed = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (needed <= 0)
        return {};
    std::string out(static_cast<std::size_t>(needed), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), out.data(), needed, nullptr, nullptr);
    return out;
}

inline std::wstring utf8_to_wide(const std::string &s) {
    if (s.empty())
        return {};
    int needed = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (needed <= 0)
        return {};
    std::wstring out(static_cast<std::size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), needed);
    return out;
}

inline bool wait_async_info(IUnknown *async_obj, ABI::Windows::UI::Core::ICoreDispatcher *dispatcher) {
    if (!async_obj)
        return false;
    ComPtr<IAsyncInfo> info;
    if (FAILED(async_obj->QueryInterface(IID_PPV_ARGS(info.put()))) || !info)
        return false;
    AsyncStatus status = AsyncStatus::Started;
    while (SUCCEEDED(info->get_Status(&status)) && status == AsyncStatus::Started) {
        if (dispatcher) {
            dispatcher->ProcessEvents(ABI::Windows::UI::Core::CoreProcessEventsOption_ProcessAllIfPresent);
        }
        Sleep(10);
    }
    return status == AsyncStatus::Completed;
}

template <typename AsyncOp, typename ResultPtr>
inline bool await_async(AsyncOp *op, ABI::Windows::UI::Core::ICoreDispatcher *dispatcher, ResultPtr *out_result) {
    if (!op)
        return false;
    if (!wait_async_info(op, dispatcher))
        return false;
    return SUCCEEDED(op->GetResults(out_result));
}

inline bool await_async_action(ABI::Windows::Foundation::IAsyncAction *action,
                               ABI::Windows::UI::Core::ICoreDispatcher *dispatcher) {
    if (!action)
        return false;
    if (!wait_async_info(action, dispatcher))
        return false;
    return SUCCEEDED(action->GetResults());
}

// Global UWP CoreWindow state managed by main.cpp.
ABI::Windows::UI::Core::ICoreWindow *core_window();
ABI::Windows::UI::Core::ICoreDispatcher *core_dispatcher();
bool window_closed();
bool consume_window_resized(int *out_width, int *out_height);
void get_window_pixel_size(int *out_width, int *out_height);
void request_window_close();

// Keyboard events captured on CoreWindow.
void on_core_key_event(unsigned vk, bool down);
void on_core_char_event(unsigned ch);

// Writable UWP LocalState folder and interactive first-run asset setup.
std::filesystem::path local_folder_path();
ComPtr<ABI::Windows::Storage::IStorageFolder> local_folder();
std::filesystem::path run_asset_setup();
bool show_message_dialog(const std::wstring &title, const std::wstring &content, bool ok_cancel);

} // namespace gex::uwp
