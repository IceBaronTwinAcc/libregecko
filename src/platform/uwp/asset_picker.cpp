#include "uwp_runtime.h"

#include "gex/platform/asset_setup.h"

#include <windows.foundation.collections.h>
#include <windows.storage.h>

#include <algorithm>
#include <cwctype>
#include <string>
#include <vector>

namespace {

using gex::uwp::ComPtr;
using gex::uwp::HString;

// Minimal WinRT ABI declarations for Windows.UI.Popups and Windows.Storage.Pickers
// (not included in mingw-w64's WinRT headers; GUIDs verified from Windows 10/11 SDK).

struct IUICommand : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Label(HSTRING *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Label(HSTRING value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Invoked(IUnknown **value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Invoked(IUnknown *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Id(IInspectable **value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Id(IInspectable *value) = 0;
};

struct IUICommandFactory : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE Create(HSTRING label, IUICommand **instance) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateWithHandler(HSTRING label, IUnknown *action, IUICommand **instance) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateWithHandlerAndId(HSTRING label, IUnknown *action, IInspectable *commandId,
                                                             IUICommand **instance) = 0;
};

struct IUICommandVector : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE GetAt(UINT32 index, IUICommand **item) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Size(UINT32 *size) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetView(IInspectable **view) = 0;
    virtual HRESULT STDMETHODCALLTYPE IndexOf(IUICommand *value, UINT32 *index, boolean *found) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetAt(UINT32 index, IUICommand *item) = 0;
    virtual HRESULT STDMETHODCALLTYPE InsertAt(UINT32 index, IUICommand *item) = 0;
    virtual HRESULT STDMETHODCALLTYPE RemoveAt(UINT32 index) = 0;
    virtual HRESULT STDMETHODCALLTYPE Append(IUICommand *item) = 0;
    virtual HRESULT STDMETHODCALLTYPE RemoveAtEnd() = 0;
    virtual HRESULT STDMETHODCALLTYPE Clear() = 0;
};

struct IAsyncOperation_IUICommand : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE put_Completed(IUnknown *handler) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Completed(IUnknown **handler) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetResults(IUICommand **results) = 0;
};

struct IMessageDialog : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Title(HSTRING *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Title(HSTRING value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Commands(IUICommandVector **value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_DefaultCommandIndex(UINT32 *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_DefaultCommandIndex(UINT32 value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_CancelCommandIndex(UINT32 *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_CancelCommandIndex(UINT32 value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Content(HSTRING *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Content(HSTRING value) = 0;
    virtual HRESULT STDMETHODCALLTYPE ShowAsync(IAsyncOperation_IUICommand **op) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Options(UINT32 *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Options(UINT32 value) = 0;
};

struct IMessageDialogFactory : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE Create(HSTRING content, IMessageDialog **dialog) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateWithTitle(HSTRING content, HSTRING title, IMessageDialog **dialog) = 0;
};

struct IHStringVector : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE GetAt(UINT32 index, HSTRING *item) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Size(UINT32 *size) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetView(IInspectable **view) = 0;
    virtual HRESULT STDMETHODCALLTYPE IndexOf(HSTRING value, UINT32 *index, boolean *found) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetAt(UINT32 index, HSTRING item) = 0;
    virtual HRESULT STDMETHODCALLTYPE InsertAt(UINT32 index, HSTRING item) = 0;
    virtual HRESULT STDMETHODCALLTYPE RemoveAt(UINT32 index) = 0;
    virtual HRESULT STDMETHODCALLTYPE Append(HSTRING item) = 0;
    virtual HRESULT STDMETHODCALLTYPE RemoveAtEnd() = 0;
    virtual HRESULT STDMETHODCALLTYPE Clear() = 0;
};

struct IFolderPicker : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_ViewMode(INT32 *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_ViewMode(INT32 value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_SettingsIdentifier(HSTRING *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_SettingsIdentifier(HSTRING value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_SuggestedStartLocation(INT32 *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_SuggestedStartLocation(INT32 value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_CommitButtonText(HSTRING *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_CommitButtonText(HSTRING value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_FileTypeFilter(IHStringVector **value) = 0;
    virtual HRESULT STDMETHODCALLTYPE PickSingleFolderAsync(
        ABI::Windows::Foundation::IAsyncOperation<ABI::Windows::Storage::StorageFolder *> **operation) = 0;
};

// Verified Windows SDK WinRT interface IIDs.
const IID kIidMessageDialogFactory = {
    0x2d161777, 0xa66f, 0x4ea5, {0xbb, 0x87, 0x79, 0x3f, 0xfa, 0x49, 0x41, 0xf2}};
const IID kIidUICommandFactory = {
    0xa21a8189, 0x26b0, 0x4676, {0xae, 0x94, 0x54, 0x04, 0x1b, 0xc1, 0x25, 0xe8}};
const IID kIidFolderPicker = {
    0x084f7799, 0xf3fb, 0x400a, {0x99, 0xb1, 0x7b, 0x4a, 0x77, 0x2f, 0xd6, 0x0d}};

bool equals_icase(const std::wstring &a, const wchar_t *b) {
    std::size_t i = 0;
    for (; b[i] != L'\0'; ++i) {
        if (i >= a.size())
            return false;
        if (std::towlower(a[i]) != std::towlower(b[i]))
            return false;
    }
    return i == a.size();
}

std::wstring storage_item_name(IInspectable *item) {
    if (!item)
        return {};
    ComPtr<ABI::Windows::Storage::IStorageItem> si;
    if (FAILED(item->QueryInterface(IID_PPV_ARGS(si.put()))) || !si)
        return {};
    HString name;
    if (FAILED(si->get_Name(name.put())))
        return {};
    return name.to_wstring();
}

ComPtr<ABI::Windows::Storage::IStorageFolder> find_subfolder_icase(ABI::Windows::Storage::IStorageFolder *parent,
                                                                   const wchar_t *target) {
    using FolderVec = ABI::Windows::Foundation::Collections::IVectorView<ABI::Windows::Storage::StorageFolder *>;
    ComPtr<ABI::Windows::Foundation::IAsyncOperation<FolderVec *>> op;
    if (FAILED(parent->GetFoldersAsyncOverloadDefaultOptionsStartAndCount(op.put())) || !op)
        return {};
    ComPtr<FolderVec> folders;
    if (!gex::uwp::await_async(op.get(), gex::uwp::core_dispatcher(), folders.put()) || !folders)
        return {};

    UINT32 count = 0;
    if (FAILED(folders->get_Size(&count)))
        return {};
    for (UINT32 i = 0; i < count; ++i) {
        ComPtr<ABI::Windows::Storage::IStorageFolder> sub;
        if (SUCCEEDED(folders->GetAt(i, sub.put())) && sub) {
            if (equals_icase(storage_item_name(sub.get()), target))
                return sub;
        }
    }
    return {};
}

bool has_file_icase(ABI::Windows::Storage::IStorageFolder *parent, const wchar_t *target) {
    using FileVec = ABI::Windows::Foundation::Collections::IVectorView<ABI::Windows::Storage::StorageFile *>;
    ComPtr<ABI::Windows::Foundation::IAsyncOperation<FileVec *>> op;
    if (FAILED(parent->GetFilesAsyncOverloadDefaultOptionsStartAndCount(op.put())) || !op)
        return false;
    ComPtr<FileVec> files;
    if (!gex::uwp::await_async(op.get(), gex::uwp::core_dispatcher(), files.put()) || !files)
        return false;

    UINT32 count = 0;
    if (FAILED(files->get_Size(&count)))
        return false;
    for (UINT32 i = 0; i < count; ++i) {
        ComPtr<ABI::Windows::Storage::IStorageFile> f;
        if (SUCCEEDED(files->GetAt(i, f.put())) && f) {
            if (equals_icase(storage_item_name(f.get()), target))
                return true;
        }
    }
    return false;
}

bool folder_has_required_assets(ABI::Windows::Storage::IStorageFolder *folder) {
    if (!folder)
        return false;
    if (!has_file_icase(folder, L"GEX.exe"))
        return false;
    auto sfx = find_subfolder_icase(folder, L"SFX");
    if (!sfx || !has_file_icase(sfx.get(), L"GEX.SFX"))
        return false;
    auto idl = find_subfolder_icase(folder, L"IDL");
    if (!idl || !has_file_icase(idl.get(), L"GEX000.IDL"))
        return false;
    auto lev = find_subfolder_icase(folder, L"LEV");
    return static_cast<bool>(lev);
}

ComPtr<ABI::Windows::Storage::IStorageFolder> resolve_source_folder(ABI::Windows::Storage::IStorageFolder *picked) {
    if (!picked)
        return {};
    if (folder_has_required_assets(picked)) {
        picked->AddRef();
        return ComPtr<ABI::Windows::Storage::IStorageFolder>(picked);
    }
    auto gex_sub = find_subfolder_icase(picked, L"Gex");
    if (gex_sub && folder_has_required_assets(gex_sub.get()))
        return gex_sub;
    return {};
}

struct AssetFolder {
    std::wstring name;
    std::vector<ComPtr<ABI::Windows::Storage::IStorageFile>> files;
    std::vector<AssetFolder> children;
};

ComPtr<IMessageDialog> create_message_dialog(const std::wstring &title, const std::wstring &content) {
    HString class_name(L"Windows.UI.Popups.MessageDialog");
    ComPtr<IMessageDialogFactory> factory;
    ComPtr<IMessageDialog> dialog;
    if (SUCCEEDED(RoGetActivationFactory(class_name.get(), kIidMessageDialogFactory, factory.put_void())) && factory) {
        HString htitle(title);
        HString hcontent(content);
        if (FAILED(factory->CreateWithTitle(hcontent.get(), htitle.get(), dialog.put())))
            dialog.reset();
    }
    return dialog;
}

bool add_dialog_command(IMessageDialog *dialog, const wchar_t *label, ComPtr<IUICommand> &command) {
    HString class_name(L"Windows.UI.Popups.UICommand");
    HString text(label);
    ComPtr<IUICommandFactory> factory;
    ComPtr<IUICommandVector> commands;
    return SUCCEEDED(RoGetActivationFactory(class_name.get(), kIidUICommandFactory, factory.put_void())) && factory &&
           SUCCEEDED(factory->Create(text.get(), command.put())) && command &&
           SUCCEEDED(dialog->get_Commands(commands.put())) && commands &&
           SUCCEEDED(commands->Append(command.get()));
}

class CopyProgress {
  public:
    bool show() {
        dialog_ = create_message_dialog(L"Gex", L"Copying game files, this may take a while...");
        ComPtr<IUICommand> cancel;
        if (!dialog_ || !add_dialog_command(dialog_.get(), L"Cancel", cancel) ||
            FAILED(dialog_->put_CancelCommandIndex(0)) ||
            FAILED(dialog_->ShowAsync(operation_.put())) || !operation_ ||
            FAILED(operation_->QueryInterface(IID_PPV_ARGS(info_.put())))) {
            OutputDebugStringW(L"Gex: could not open the system setup dialog.\n");
            return false;
        }
        return true;
    }

    ~CopyProgress() {
        close();
    }

    bool close() {
        bool closed = true;
        if (info_) {
            if (running())
                info_->Cancel();
            const auto deadline = GetTickCount64() + 1000;
            while (running() && GetTickCount64() < deadline) {
                pump();
                Sleep(10);
            }
            closed = !running();
            info_.reset();
        }
        operation_.reset();
        dialog_.reset();
        if (!closed)
            OutputDebugStringW(L"Gex: the system setup dialog did not close.\n");
        return closed;
    }

    bool poll() {
        pump();
        return !interrupted();
    }

    bool interrupted() const {
        return gex::uwp::window_closed() || !running();
    }

    template <typename Op, typename Result>
    bool wait(Op *op, Result *result) {
        ComPtr<IAsyncInfo> info;
        if (FAILED(op->QueryInterface(IID_PPV_ARGS(info.put()))))
            return false;
        AsyncStatus status{};
        while (SUCCEEDED(info->get_Status(&status))) {
            if (!poll()) {
                info->Cancel();
                return false;
            }
            if (status != AsyncStatus::Started)
                return status == AsyncStatus::Completed && SUCCEEDED(op->GetResults(result));
            Sleep(10);
        }
        return false;
    }

  private:
    static void pump() {
        if (auto *dispatcher = gex::uwp::core_dispatcher())
            dispatcher->ProcessEvents(ABI::Windows::UI::Core::CoreProcessEventsOption_ProcessAllIfPresent);
    }

    bool running() const {
        AsyncStatus status{};
        return info_ && SUCCEEDED(info_->get_Status(&status)) && status == AsyncStatus::Started;
    }

    ComPtr<IMessageDialog> dialog_;
    ComPtr<IAsyncOperation_IUICommand> operation_;
    ComPtr<IAsyncInfo> info_;
};

bool scan_folder(ABI::Windows::Storage::IStorageFolder *src, AssetFolder &folder, bool &has_files,
                 CopyProgress &progress) {
    using FileVec = ABI::Windows::Foundation::Collections::IVectorView<ABI::Windows::Storage::StorageFile *>;
    using FolderVec = ABI::Windows::Foundation::Collections::IVectorView<ABI::Windows::Storage::StorageFolder *>;
    if (!progress.poll())
        return false;
    ComPtr<ABI::Windows::Foundation::IAsyncOperation<FileVec *>> files_op;
    ComPtr<FileVec> files;
    UINT32 count = 0;
    if (FAILED(src->GetFilesAsyncOverloadDefaultOptionsStartAndCount(files_op.put())) || !files_op ||
        !progress.wait(files_op.get(), files.put()) || !files || FAILED(files->get_Size(&count)))
        return false;
    folder.files.resize(count);
    for (UINT32 i = 0; i < count; ++i) {
        if (FAILED(files->GetAt(i, folder.files[i].put())) || !folder.files[i])
            return false;
    }
    has_files = has_files || count != 0;

    ComPtr<ABI::Windows::Foundation::IAsyncOperation<FolderVec *>> folders_op;
    ComPtr<FolderVec> folders;
    if (FAILED(src->GetFoldersAsyncOverloadDefaultOptionsStartAndCount(folders_op.put())) || !folders_op ||
        !progress.wait(folders_op.get(), folders.put()) || !folders || FAILED(folders->get_Size(&count)))
        return false;
    folder.children.resize(count);
    for (UINT32 i = 0; i < count; ++i) {
        ComPtr<ABI::Windows::Storage::IStorageFolder> sub;
        if (FAILED(folders->GetAt(i, sub.put())) || !sub)
            return false;
        auto &child = folder.children[i];
        child.name = storage_item_name(sub.get());
        if (child.name.empty() || !scan_folder(sub.get(), child, has_files, progress))
            return false;
    }
    return true;
}

bool copy_folder_recursive(const AssetFolder &source, ABI::Windows::Storage::IStorageFolder *dst,
                           CopyProgress &progress) {
    using namespace ABI::Windows::Storage;
    for (const auto &file : source.files) {
        const auto name = storage_item_name(file.get());
        if (name.empty() || gex::uwp::window_closed())
            return false;
        HString hname(name);
        ComPtr<ABI::Windows::Foundation::IAsyncOperation<StorageFile *>> op;
        ComPtr<IStorageFile> result;
        if (FAILED(file->CopyOverload(dst, hname.get(), NameCollisionOption_ReplaceExisting, op.put())) || !op ||
            !progress.wait(op.get(), result.put()))
            return false;
    }
    for (const auto &child : source.children) {
        HString name(child.name);
        ComPtr<ABI::Windows::Foundation::IAsyncOperation<StorageFolder *>> op;
        ComPtr<IStorageFolder> sub;
        if (gex::uwp::window_closed() ||
            FAILED(dst->CreateFolderAsync(name.get(), CreationCollisionOption_OpenIfExists, op.put())) || !op ||
            !progress.wait(op.get(), sub.put()) || !sub ||
            !copy_folder_recursive(child, sub.get(), progress))
            return false;
    }
    return true;
}

ComPtr<ABI::Windows::Storage::IStorageFolder> pick_single_folder() {
    HString class_name(L"Windows.Storage.Pickers.FolderPicker");
    ComPtr<IInspectable> insp;
    if (FAILED(RoActivateInstance(class_name.get(), insp.put())) || !insp)
        return {};

    ComPtr<IFolderPicker> picker;
    if (FAILED(insp->QueryInterface(kIidFolderPicker, picker.put_void())) || !picker)
        return {};

    // PickerLocationId::ComputerFolder = 1
    picker->put_SuggestedStartLocation(1);

    ComPtr<IHStringVector> filter;
    if (SUCCEEDED(picker->get_FileTypeFilter(filter.put())) && filter) {
        HString star(L"*");
        filter->Append(star.get());
    }

    ComPtr<ABI::Windows::Foundation::IAsyncOperation<ABI::Windows::Storage::StorageFolder *>> op;
    if (FAILED(picker->PickSingleFolderAsync(op.put())) || !op)
        return {};

    ComPtr<ABI::Windows::Storage::IStorageFolder> picked;
    if (!gex::uwp::await_async(op.get(), gex::uwp::core_dispatcher(), picked.put()))
        return {};
    return picked;
}

} // namespace

namespace gex::uwp {

bool show_message_dialog(const std::wstring &title, const std::wstring &content, bool ok_cancel) {
    auto dlg = create_message_dialog(title, content);
    if (!dlg)
        return false;

    ComPtr<IUICommand> ok_cmd;
    ComPtr<IUICommand> cancel_cmd;
    if (ok_cancel) {
        if (!add_dialog_command(dlg.get(), L"OK", ok_cmd) ||
            !add_dialog_command(dlg.get(), L"Cancel", cancel_cmd) || FAILED(dlg->put_DefaultCommandIndex(0)) ||
            FAILED(dlg->put_CancelCommandIndex(1))) {
            OutputDebugStringW(L"Gex: could not configure the setup dialog commands.\n");
            return false;
        }
    }

    ComPtr<IAsyncOperation_IUICommand> op;
    if (FAILED(dlg->ShowAsync(op.put())) || !op)
        return false;

    ComPtr<IUICommand> chosen;
    if (!await_async(op.get(), core_dispatcher(), chosen.put()))
        return false;

    if (!ok_cancel)
        return true;
    if (!chosen || !ok_cmd)
        return false;
    ComPtr<IUnknown> chosen_identity;
    ComPtr<IUnknown> ok_identity;
    return SUCCEEDED(chosen->QueryInterface(IID_PPV_ARGS(chosen_identity.put()))) &&
           SUCCEEDED(ok_cmd->QueryInterface(IID_PPV_ARGS(ok_identity.put()))) &&
           chosen_identity.get() == ok_identity.get();
}

std::filesystem::path run_asset_setup() {
    const auto base = local_folder_path();
    if (base.empty())
        return {};
    const auto dest = base / "Gex";
    if (gex::has_required_assets(dest))
        return dest;

    // Match the established popup wording across all platforms.
    if (!show_message_dialog(L"Gex", L"Select the original Gex installation folder", true))
        return {};

    auto root_folder = local_folder();
    if (!root_folder)
        return {};

    while (!window_closed()) {
        auto picked = pick_single_folder();
        if (!picked)
            return {};

        auto src = resolve_source_folder(picked.get());
        if (!src)
            continue; // Invalid folder: reopen the picker, matching other platforms.

        CopyProgress progress;
        if (!progress.show())
            return {};
        AssetFolder source;
        bool has_files = false;
        if (!scan_folder(src.get(), source, has_files, progress) || !has_files) {
            const bool interrupted = progress.interrupted();
            progress.close();
            if (!interrupted)
                show_message_dialog(L"Gex", L"Failed to copy GEX assets.", false);
            return {};
        }

        HString gex_name(L"Gex");
        ComPtr<ABI::Windows::Foundation::IAsyncOperation<ABI::Windows::Storage::StorageFolder *>> mk_op;
        ComPtr<ABI::Windows::Storage::IStorageFolder> dst_folder;
        if (FAILED(root_folder->CreateFolderAsync(
                gex_name.get(), ABI::Windows::Storage::CreationCollisionOption_OpenIfExists, mk_op.put())) ||
            !mk_op || !progress.wait(mk_op.get(), dst_folder.put()) || !dst_folder ||
            !copy_folder_recursive(source, dst_folder.get(), progress) ||
            !gex::has_required_assets(dest)) {
            const bool interrupted = progress.interrupted();
            progress.close();
            if (!interrupted)
                show_message_dialog(L"Gex", L"Failed to copy GEX assets.", false);
            return {};
        }

        return dest;
    }

    return {};
}

} // namespace gex::uwp
