#include "gex/platform/asset_setup.h"

#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>

#include <string>

namespace gex {

namespace {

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

bool pick_folder_legacy(const std::wstring &title, std::filesystem::path &out_path) {
    BROWSEINFOW bi{};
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
    const int choice = MessageBoxW(nullptr, wide_message.c_str(), wide_title.c_str(),
                                   MB_OKCANCEL | MB_ICONINFORMATION | MB_SETFOREGROUND);
    return choice == IDOK;
}

void platform_show_asset_error(const char *title, const char *message) {
    const std::wstring wide_title = utf8_to_wide(title ? title : "Gex");
    const std::wstring wide_message = utf8_to_wide(message ? message : "");
    MessageBoxW(nullptr, wide_message.c_str(), wide_title.c_str(), MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
}

AssetPickStatus platform_pick_asset_folder_ex(const char *title, std::filesystem::path &out_path) {
    return platform_pick_asset_folder(title, out_path) ? AssetPickStatus::Selected : AssetPickStatus::Cancelled;
}

bool platform_pick_asset_folder(const char *title, std::filesystem::path &out_path) {
    const std::wstring wide_title = utf8_to_wide(title ? title : "Select the original GEX installation folder");

    const HRESULT init_hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    const bool should_uninit = SUCCEEDED(init_hr);

    IFileOpenDialog *dialog = nullptr;
    const HRESULT create_hr =
        CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog));
    if (FAILED(create_hr) || !dialog) {
        const bool ok = pick_folder_legacy(wide_title, out_path);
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
    if (SUCCEEDED(dialog->Show(nullptr))) {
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
