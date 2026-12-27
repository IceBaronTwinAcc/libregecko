#include "uwp_runtime.h"

#include <SDL.h>
#include <wrl/event.h>

#include <atomic>

namespace {

gex::uwp::ComPtr<ABI::Windows::UI::Core::ICoreWindow> window;
gex::uwp::ComPtr<ABI::Windows::UI::Core::ICoreDispatcher> dispatcher;
std::atomic<bool> closed{false};
EventRegistrationToken close_token{};
bool close_registered{};

int SDLCALL watch_close(void *, SDL_Event *event) {
    if (event->type == SDL_QUIT || event->type == SDL_APP_TERMINATING ||
        (event->type == SDL_WINDOWEVENT && event->window.event == SDL_WINDOWEVENT_CLOSE))
        closed.store(true, std::memory_order_release);
    return 1;
}

} // namespace

void gex::uwp::initialize_runtime() {
    closed.store(false, std::memory_order_release);
    SDL_InitSubSystem(SDL_INIT_EVENTS);
    HString name(L"Windows.UI.Core.CoreWindow");
    ComPtr<ABI::Windows::UI::Core::ICoreWindowStatic> statics;
    if (SUCCEEDED(RoGetActivationFactory(name.get(), IID_PPV_ARGS(statics.put()))) && statics &&
        SUCCEEDED(statics->GetForCurrentThread(window.put())) && window) {
        window->get_Dispatcher(dispatcher.put());
        using ClosedHandler =
            ABI::Windows::Foundation::ITypedEventHandler<ABI::Windows::UI::Core::CoreWindow *,
                                                         ABI::Windows::UI::Core::CoreWindowEventArgs *>;
        auto handler = Microsoft::WRL::Callback<ClosedHandler>(
            [](ABI::Windows::UI::Core::ICoreWindow *, ABI::Windows::UI::Core::ICoreWindowEventArgs *) -> HRESULT {
                closed.store(true, std::memory_order_release);
                SDL_Event event{};
                event.type = SDL_QUIT;
                SDL_PushEvent(&event);
                return S_OK;
            });
        close_registered = SUCCEEDED(window->add_Closed(handler.Get(), &close_token));
        // First-run dialogs precede SDL's event pump and its activation handler.
        window->Activate();
    }
    SDL_AddEventWatch(watch_close, nullptr);
}

void gex::uwp::shutdown_runtime() {
    SDL_DelEventWatch(watch_close, nullptr);
    if (window && close_registered)
        window->remove_Closed(close_token);
    close_registered = false;
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
    dispatcher.reset();
    window.reset();
}

ABI::Windows::UI::Core::ICoreDispatcher *gex::uwp::core_dispatcher() {
    return dispatcher.get();
}

bool gex::uwp::window_closed() {
    return closed.load(std::memory_order_acquire);
}

gex::uwp::ComPtr<ABI::Windows::Storage::IStorageFolder> gex::uwp::local_folder() {
    HString class_name(L"Windows.Storage.ApplicationData");
    ComPtr<ABI::Windows::Storage::IApplicationDataStatics> statics;
    if (FAILED(RoGetActivationFactory(class_name.get(), IID_PPV_ARGS(statics.put()))) || !statics)
        return {};
    ComPtr<ABI::Windows::Storage::IApplicationData> app_data;
    if (FAILED(statics->get_Current(app_data.put())) || !app_data)
        return {};
    ComPtr<ABI::Windows::Storage::IStorageFolder> folder;
    if (FAILED(app_data->get_LocalFolder(folder.put())) || !folder)
        return {};
    return folder;
}

std::filesystem::path gex::uwp::local_folder_path() {
    auto folder = local_folder();
    if (!folder)
        return {};
    ComPtr<ABI::Windows::Storage::IStorageItem> item;
    if (FAILED(folder->QueryInterface(IID_PPV_ARGS(item.put()))) || !item)
        return {};
    HString path;
    if (FAILED(item->get_Path(path.put())))
        return {};
    return std::filesystem::path(path.to_wstring());
}
