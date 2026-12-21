#include "gex/platform/asset_setup.h"

#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>

#include <string>

namespace gex {

namespace {

constexpr WORD kAppIconResourceId = 101;
constexpr wchar_t kOwnerWindowClass[] = L"GexAssetSetupOwner";

std::wstring utf8_to_wide(const char *text) {
    if (!text || !*text)
        return {};
    const int needed = MultiByteToWideChar(CP_UTF8, 0, text, -1, nullptr, 0);
    if (needed <= 1)
        return {};
    std::wstring result(static_cast<std::size_t>(needed - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text, -1, result.data(), needed);
    return result;
}

class ScopedSetupOwnerWindow {
  public:
    ScopedSetupOwnerWindow() {
        HINSTANCE hinst = GetModuleHandleW(nullptr);
        icon_big_ = static_cast<HICON>(LoadImageW(hinst, MAKEINTRESOURCEW(kAppIconResourceId), IMAGE_ICON,
                                                  GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0));
        icon_small_ = static_cast<HICON>(LoadImageW(hinst, MAKEINTRESOURCEW(kAppIconResourceId), IMAGE_ICON,
                                                    GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0));

        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = DefWindowProcW;
        wc.hInstance = hinst;
        wc.hIcon = icon_big_;
        wc.hIconSm = icon_small_ ? icon_small_ : icon_big_;
        wc.lpszClassName = kOwnerWindowClass;
        RegisterClassExW(&wc);

        hwnd_ = CreateWindowExW(0, kOwnerWindowClass, L"Gex", WS_OVERLAPPED, 0, 0, 0, 0, nullptr, nullptr, hinst,
                                nullptr);
        if (hwnd_) {
            if (icon_big_)
                SendMessageW(hwnd_, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon_big_));
            if (icon_small_ || icon_big_)
                SendMessageW(hwnd_, WM_SETICON, ICON_SMALL,
                             reinterpret_cast<LPARAM>(icon_small_ ? icon_small_ : icon_big_));
        }
    }

    ~ScopedSetupOwnerWindow() {
        if (hwnd_)
            DestroyWindow(hwnd_);
        if (icon_small_)
            DestroyIcon(icon_small_);
        if (icon_big_)
            DestroyIcon(icon_big_);
    }

    HWND hwnd() const {
        return hwnd_;
    }

    bool has_icon() const {
        return icon_big_ != nullptr || icon_small_ != nullptr;
    }

  private:
    HWND hwnd_ = nullptr;
    HICON icon_big_ = nullptr;
    HICON icon_small_ = nullptr;
};

bool pick_folder_legacy(HWND owner, const std::wstring &title, std::filesystem::path &out_path) {
    BROWSEINFOW bi{};
    bi.hwndOwner = owner;
    bi.lpszTitle = title.c_str();
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_NONEWFOLDERBUTTON;

    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (!pidl)
        return false;

    wchar_t path_buf[MAX_PATH]{};
    const bool ok = SHGetPathFromIDListW(pidl, path_buf) != FALSE;
    CoTaskMemFree(pidl);
    if (!ok || path_buf[0] == L'\0')
        return false;

    out_path = std::filesystem::path(path_buf);
    return true;
}

} // namespace

bool platform_show_asset_prompt(const char *title, const char *message) {
    const std::wstring wide_title = utf8_to_wide(title ? title : "Gex");
    const std::wstring wide_message = utf8_to_wide(message ? message : "");
    ScopedSetupOwnerWindow owner;
    if (owner.has_icon()) {
        MSGBOXPARAMSW params{};
        params.cbSize = sizeof(params);
        params.hwndOwner = owner.hwnd();
        params.hInstance = GetModuleHandleW(nullptr);
        params.lpszText = wide_message.c_str();
        params.lpszCaption = wide_title.c_str();
        params.dwStyle = MB_OKCANCEL | MB_USERICON | MB_SETFOREGROUND;
        params.lpszIcon = MAKEINTRESOURCEW(kAppIconResourceId);
        return MessageBoxIndirectW(&params) == IDOK;
    }
    const int choice = MessageBoxW(owner.hwnd(), wide_message.c_str(), wide_title.c_str(),
                                   MB_OKCANCEL | MB_ICONINFORMATION | MB_SETFOREGROUND);
    return choice == IDOK;
}

void platform_show_asset_error(const char *title, const char *message) {
    const std::wstring wide_title = utf8_to_wide(title ? title : "Gex");
    const std::wstring wide_message = utf8_to_wide(message ? message : "");
    ScopedSetupOwnerWindow owner;
    MessageBoxW(owner.hwnd(), wide_message.c_str(), wide_title.c_str(), MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
}

AssetPickStatus platform_pick_asset_folder_ex(const char *title, std::filesystem::path &out_path) {
    return platform_pick_asset_folder(title, out_path) ? AssetPickStatus::Selected : AssetPickStatus::Cancelled;
}

bool platform_pick_asset_folder(const char *title, std::filesystem::path &out_path) {
    const std::wstring wide_title = utf8_to_wide(title ? title : "Select the original GEX installation folder");
    ScopedSetupOwnerWindow owner;

    const HRESULT init_hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    const bool should_uninit = SUCCEEDED(init_hr);

    IFileOpenDialog *dialog = nullptr;
    const HRESULT create_hr =
        CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog));
    if (FAILED(create_hr) || !dialog) {
        const bool ok = pick_folder_legacy(owner.hwnd(), wide_title, out_path);
        if (should_uninit)
            CoUninitialize();
        return ok;
    }

    DWORD options = 0;
    if (SUCCEEDED(dialog->GetOptions(&options))) {
        dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
    }
    dialog->SetTitle(wide_title.c_str());

    bool picked = false;
    if (SUCCEEDED(dialog->Show(owner.hwnd()))) {
        IShellItem *item = nullptr;
        if (SUCCEEDED(dialog->GetResult(&item)) && item) {
            PWSTR file_path = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &file_path)) && file_path) {
                out_path = std::filesystem::path(file_path);
                CoTaskMemFree(file_path);
                picked = !out_path.empty();
            }
            item->Release();
        }
    }

    dialog->Release();
    if (should_uninit)
        CoUninitialize();
    return picked;
}

} // namespace gex
