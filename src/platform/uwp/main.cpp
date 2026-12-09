#include "uwp_runtime.h"

#include "gex/engine/sound_bank.h"
#include "gex/game/retail_data.h"
#include "gex/game/settings.h"
#include "gex/platform/video.h"

#include <windows.applicationmodel.core.h>
#include <windows.graphics.display.h>
#include <windows.storage.h>
#include <windows.ui.core.h>

#include <atomic>
#include <cmath>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>

extern "C" {
int GameMain(int skipIntro);
void SND_Destroy();
}

namespace {

using gex::uwp::ComPtr;
using gex::uwp::HString;

ABI::Windows::UI::Core::ICoreWindow *g_core_window = nullptr;
ABI::Windows::UI::Core::ICoreDispatcher *g_core_dispatcher = nullptr;
gex::VideoWindow *g_active_video = nullptr;
bool g_window_active = false;
std::atomic<bool> g_window_closed{false};
std::atomic<bool> g_window_resized{false};
std::atomic<int> g_window_width{1920};
std::atomic<int> g_window_height{1080};

float query_dpi_scale() {
    HString class_name(L"Windows.Graphics.Display.DisplayInformation");
    ComPtr<ABI::Windows::Graphics::Display::IDisplayInformationStatics> statics;
    if (FAILED(RoGetActivationFactory(class_name.get(), IID_PPV_ARGS(statics.put()))) || !statics)
        return 1.0f;
    ComPtr<ABI::Windows::Graphics::Display::IDisplayInformation> info;
    if (FAILED(statics->GetForCurrentView(info.put())) || !info)
        return 1.0f;
    FLOAT dpi = 96.0f;
    if (SUCCEEDED(info->get_LogicalDpi(&dpi)) && dpi > 0.0f)
        return dpi / 96.0f;
    return 1.0f;
}

void update_window_size_from_bounds(float dip_w, float dip_h) {
    const float scale = query_dpi_scale();
    const int pw = static_cast<int>(std::lround(dip_w * scale));
    const int ph = static_cast<int>(std::lround(dip_h * scale));
    if (pw > 0 && ph > 0) {
        g_window_width.store(pw, std::memory_order_release);
        g_window_height.store(ph, std::memory_order_release);
        g_window_resized.store(true, std::memory_order_release);
    }
}

template <typename HandlerInterface, typename Sender, typename Args, typename Fn>
class TypedEventHandlerImpl final : public HandlerInterface {
  public:
    explicit TypedEventHandlerImpl(Fn fn) : fn_(std::move(fn)) {}
    ULONG STDMETHODCALLTYPE AddRef() override {
        return ++ref_;
    }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG n = --ref_;
        if (n == 0)
            delete this;
        return n;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppv) override {
        if (!ppv)
            return E_POINTER;
        if (riid == IID_IUnknown || riid == __uuidof(HandlerInterface)) {
            *ppv = static_cast<HandlerInterface *>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE Invoke(Sender *sender, Args *args) override {
        fn_(sender, args);
        return S_OK;
    }

  private:
    std::atomic<ULONG> ref_{1};
    Fn fn_;
};

template <typename HandlerInterface, typename Sender, typename Args, typename Fn>
HandlerInterface *make_typed_handler(Fn &&fn) {
    return new TypedEventHandlerImpl<HandlerInterface, Sender, Args, std::decay_t<Fn>>(std::forward<Fn>(fn));
}

// Minimal WinRT ABI declarations for Windows.UI.Core.SystemNavigationManager so
// pressing the Xbox B button does not suspend/navigate away to the Home screen.
struct IBackRequestedEventArgs : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Handled(boolean *value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Handled(boolean value) = 0;
};

struct IBackRequestedEventHandler : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Invoke(IInspectable *sender, IBackRequestedEventArgs *args) = 0;
};

struct ISystemNavigationManager : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE add_BackRequested(IBackRequestedEventHandler *handler,
                                                        EventRegistrationToken *token) = 0;
    virtual HRESULT STDMETHODCALLTYPE remove_BackRequested(EventRegistrationToken token) = 0;
};

struct ISystemNavigationManagerStatics : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE GetForCurrentView(ISystemNavigationManager **result) = 0;
};

constexpr GUID kIID_ISystemNavigationManagerStatics = {
    0xdc52b5ce, 0xbee0, 0x4305, {0x8c, 0x54, 0x68, 0x22, 0x8e, 0xd6, 0x83, 0xb5}};
constexpr GUID kIID_IBackRequestedEventHandler = {
    0xca821060, 0x002b, 0x526d, {0x81, 0x22, 0x98, 0x26, 0x30, 0xd7, 0xcd, 0xbe}};

class BackRequestedHandler final : public IBackRequestedEventHandler {
  public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppv) override {
        if (!ppv)
            return E_POINTER;
        if (riid == IID_IUnknown || riid == kIID_IBackRequestedEventHandler || riid == __uuidof(IAgileObject)) {
            *ppv = static_cast<IBackRequestedEventHandler *>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {
        return static_cast<ULONG>(InterlockedIncrement(&refs_));
    }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG r = static_cast<ULONG>(InterlockedDecrement(&refs_));
        if (r == 0)
            delete this;
        return r;
    }
    HRESULT STDMETHODCALLTYPE Invoke(IInspectable *, IBackRequestedEventArgs *args) override {
        if (args)
            args->put_Handled(TRUE);
        return S_OK;
    }

  private:
    LONG refs_{1};
};

void suppress_system_back_navigation() {
    HString class_name(L"Windows.UI.Core.SystemNavigationManager");
    ComPtr<ISystemNavigationManagerStatics> statics;
    if (FAILED(RoGetActivationFactory(class_name.get(), kIID_ISystemNavigationManagerStatics,
                                      reinterpret_cast<void **>(statics.put()))) ||
        !statics) {
        return;
    }
    ComPtr<ISystemNavigationManager> mgr;
    if (FAILED(statics->GetForCurrentView(mgr.put())) || !mgr)
        return;
    auto *handler = new BackRequestedHandler();
    EventRegistrationToken tok{};
    mgr->add_BackRequested(handler, &tok);
    handler->Release();
}

class GexFrameworkView final : public ABI::Windows::ApplicationModel::Core::IFrameworkView {
  public:
    ULONG STDMETHODCALLTYPE AddRef() override {
        return ++ref_;
    }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG n = --ref_;
        if (n == 0)
            delete this;
        return n;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppv) override {
        if (!ppv)
            return E_POINTER;
        if (riid == IID_IUnknown || riid == __uuidof(IInspectable) ||
            riid == __uuidof(ABI::Windows::ApplicationModel::Core::IFrameworkView)) {
            *ppv = static_cast<ABI::Windows::ApplicationModel::Core::IFrameworkView *>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE GetIids(ULONG *iidCount, IID **iids) override {
        *iidCount = 0;
        *iids = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetRuntimeClassName(HSTRING *className) override {
        *className = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetTrustLevel(TrustLevel *trustLevel) override {
        *trustLevel = BaseTrust;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE Initialize(ABI::Windows::ApplicationModel::Core::ICoreApplicationView *) override {
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE SetWindow(ABI::Windows::UI::Core::ICoreWindow *window) override {
        g_core_window = window;
        if (!window)
            return S_OK;

        window->get_Dispatcher(&g_core_dispatcher);

        ABI::Windows::Foundation::Rect bounds{};
        if (SUCCEEDED(window->get_Bounds(&bounds))) {
            update_window_size_from_bounds(bounds.Width, bounds.Height);
        }

        using ClosedHandler =
            ABI::Windows::Foundation::ITypedEventHandler<ABI::Windows::UI::Core::CoreWindow *,
                                                         ABI::Windows::UI::Core::CoreWindowEventArgs *>;
        auto *closed_cb = make_typed_handler<ClosedHandler, ABI::Windows::UI::Core::ICoreWindow,
                                             ABI::Windows::UI::Core::ICoreWindowEventArgs>(
            [](auto *, auto *) { g_window_closed.store(true, std::memory_order_release); });
        EventRegistrationToken tok{};
        window->add_Closed(closed_cb, &tok);
        closed_cb->Release();

        using ActivatedHandler =
            ABI::Windows::Foundation::ITypedEventHandler<ABI::Windows::UI::Core::CoreWindow *,
                                                         ABI::Windows::UI::Core::WindowActivatedEventArgs *>;
        auto *activated_cb = make_typed_handler<ActivatedHandler, ABI::Windows::UI::Core::ICoreWindow,
                                                ABI::Windows::UI::Core::IWindowActivatedEventArgs>(
            [](auto *, ABI::Windows::UI::Core::IWindowActivatedEventArgs *args) {
                using namespace ABI::Windows::UI::Core;
                CoreWindowActivationState state{};
                if (args && SUCCEEDED(args->get_WindowActivationState(&state))) {
                    g_window_active = state != CoreWindowActivationState_Deactivated;
                    if (g_active_video)
                        g_active_video->keyboard().focus(g_window_active);
                }
            });
        const HRESULT activation_result = window->add_Activated(activated_cb, &tok);
        activated_cb->Release();
        if (FAILED(activation_result))
            return activation_result;

        using SizeHandler =
            ABI::Windows::Foundation::ITypedEventHandler<ABI::Windows::UI::Core::CoreWindow *,
                                                         ABI::Windows::UI::Core::WindowSizeChangedEventArgs *>;
        auto *size_cb = make_typed_handler<SizeHandler, ABI::Windows::UI::Core::ICoreWindow,
                                           ABI::Windows::UI::Core::IWindowSizeChangedEventArgs>(
            [](auto *, ABI::Windows::UI::Core::IWindowSizeChangedEventArgs *args) {
                if (!args)
                    return;
                ABI::Windows::Foundation::Size sz{};
                if (SUCCEEDED(args->get_Size(&sz))) {
                    update_window_size_from_bounds(sz.Width, sz.Height);
                }
            });
        window->add_SizeChanged(size_cb, &tok);
        size_cb->Release();

        using KeyHandler =
            ABI::Windows::Foundation::ITypedEventHandler<ABI::Windows::UI::Core::CoreWindow *,
                                                         ABI::Windows::UI::Core::KeyEventArgs *>;
        auto *key_down_cb = make_typed_handler<KeyHandler, ABI::Windows::UI::Core::ICoreWindow,
                                               ABI::Windows::UI::Core::IKeyEventArgs>(
            [](auto *, ABI::Windows::UI::Core::IKeyEventArgs *args) {
                if (!args)
                    return;
                ABI::Windows::System::VirtualKey vk{};
                if (SUCCEEDED(args->get_VirtualKey(&vk))) {
                    const unsigned key = static_cast<unsigned>(vk);
                    gex::uwp::on_core_key_event(key, true);
                    if (key == 196u || key == 141u || key == 27u) {
                        ComPtr<ABI::Windows::UI::Core::ICoreWindowEventArgs> core_args;
                        if (SUCCEEDED(args->QueryInterface(IID_PPV_ARGS(core_args.put()))) && core_args) {
                            core_args->put_Handled(TRUE);
                        }
                    }
                }
            });
        const HRESULT key_down_result = window->add_KeyDown(key_down_cb, &tok);
        key_down_cb->Release();
        if (FAILED(key_down_result))
            return key_down_result;

        auto *key_up_cb = make_typed_handler<KeyHandler, ABI::Windows::UI::Core::ICoreWindow,
                                             ABI::Windows::UI::Core::IKeyEventArgs>(
            [](auto *, ABI::Windows::UI::Core::IKeyEventArgs *args) {
                if (!args)
                    return;
                ABI::Windows::System::VirtualKey vk{};
                if (SUCCEEDED(args->get_VirtualKey(&vk))) {
                    const unsigned key = static_cast<unsigned>(vk);
                    gex::uwp::on_core_key_event(key, false);
                    if (key == 196u || key == 141u || key == 27u) {
                        ComPtr<ABI::Windows::UI::Core::ICoreWindowEventArgs> core_args;
                        if (SUCCEEDED(args->QueryInterface(IID_PPV_ARGS(core_args.put()))) && core_args) {
                            core_args->put_Handled(TRUE);
                        }
                    }
                }
            });
        const HRESULT key_up_result = window->add_KeyUp(key_up_cb, &tok);
        key_up_cb->Release();
        if (FAILED(key_up_result))
            return key_up_result;

        using CharHandler =
            ABI::Windows::Foundation::ITypedEventHandler<ABI::Windows::UI::Core::CoreWindow *,
                                                         ABI::Windows::UI::Core::CharacterReceivedEventArgs *>;
        auto *char_cb = make_typed_handler<CharHandler, ABI::Windows::UI::Core::ICoreWindow,
                                           ABI::Windows::UI::Core::ICharacterReceivedEventArgs>(
            [](auto *, ABI::Windows::UI::Core::ICharacterReceivedEventArgs *args) {
                if (!args)
                    return;
                UINT32 ch = 0;
                if (SUCCEEDED(args->get_KeyCode(&ch))) {
                    gex::uwp::on_core_char_event(static_cast<unsigned>(ch));
                }
            });
        const HRESULT char_result = window->add_CharacterReceived(char_cb, &tok);
        char_cb->Release();
        if (FAILED(char_result))
            return char_result;

        suppress_system_back_navigation();

        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE Load(HSTRING) override {
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE Run() override {
        if (g_core_window) {
            g_core_window->Activate();
        }
        if (g_core_dispatcher) {
            g_core_dispatcher->ProcessEvents(ABI::Windows::UI::Core::CoreProcessEventsOption_ProcessAllIfPresent);
        }

        const auto assets_dir = gex::uwp::run_asset_setup();
        if (assets_dir.empty() || g_window_closed.load(std::memory_order_acquire))
            return S_OK;

        std::error_code ec;
        std::filesystem::current_path(assets_dir, ec);
        if (ec) {
            gex::uwp::show_message_dialog(L"Gex", L"Could not open the Gex asset directory.", false);
            return S_OK;
        }

        const auto exe_path = assets_dir / "GEX.exe";
        if (!gex::load_retail_data_from_exe(exe_path.string().c_str())) {
            gex::uwp::show_message_dialog(L"Gex", L"Failed to load GEX.exe from the selected folder.", false);
            return S_OK;
        }

        gex_settings_init();

        auto window = gex::VideoWindow::create();
        if (!window)
            return S_OK;
        if (!gex::open_sound_bank()) {
            gex::uwp::show_message_dialog(L"Gex", L"Gex sound bank failed to load.", false);
            return S_OK;
        }

        g_active_video = window.get();
        window->keyboard().focus(g_window_active);
        gex::bind_video_window(window.get());
        gex_settings_apply_all();

        GameMain(0);

        gex::bind_video_window(nullptr);
        g_active_video = nullptr;
        SND_Destroy();
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE Uninitialize() override {
        if (g_core_dispatcher) {
            g_core_dispatcher->Release();
            g_core_dispatcher = nullptr;
        }
        g_core_window = nullptr;
        return S_OK;
    }

  private:
    std::atomic<ULONG> ref_{1};
};

class GexFrameworkViewSource final : public ABI::Windows::ApplicationModel::Core::IFrameworkViewSource {
  public:
    ULONG STDMETHODCALLTYPE AddRef() override {
        return ++ref_;
    }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG n = --ref_;
        if (n == 0)
            delete this;
        return n;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppv) override {
        if (!ppv)
            return E_POINTER;
        if (riid == IID_IUnknown || riid == __uuidof(IInspectable) ||
            riid == __uuidof(ABI::Windows::ApplicationModel::Core::IFrameworkViewSource)) {
            *ppv = static_cast<ABI::Windows::ApplicationModel::Core::IFrameworkViewSource *>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE GetIids(ULONG *iidCount, IID **iids) override {
        *iidCount = 0;
        *iids = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetRuntimeClassName(HSTRING *className) override {
        *className = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetTrustLevel(TrustLevel *trustLevel) override {
        *trustLevel = BaseTrust;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE CreateView(ABI::Windows::ApplicationModel::Core::IFrameworkView **view) override {
        if (!view)
            return E_POINTER;
        *view = new GexFrameworkView();
        return S_OK;
    }

  private:
    std::atomic<ULONG> ref_{1};
};

} // namespace

namespace gex::uwp {

ABI::Windows::UI::Core::ICoreWindow *core_window() {
    return g_core_window;
}

ABI::Windows::UI::Core::ICoreDispatcher *core_dispatcher() {
    return g_core_dispatcher;
}

bool window_closed() {
    return g_window_closed.load(std::memory_order_acquire);
}

bool consume_window_resized(int *out_width, int *out_height) {
    if (!g_window_resized.exchange(false, std::memory_order_acq_rel))
        return false;
    if (out_width)
        *out_width = g_window_width.load(std::memory_order_acquire);
    if (out_height)
        *out_height = g_window_height.load(std::memory_order_acquire);
    return true;
}

void get_window_pixel_size(int *out_width, int *out_height) {
    if (out_width)
        *out_width = g_window_width.load(std::memory_order_acquire);
    if (out_height)
        *out_height = g_window_height.load(std::memory_order_acquire);
}

void request_window_close() {
    g_window_closed.store(true, std::memory_order_release);
}

void on_core_key_event(unsigned vk, bool down) {
    if (!g_active_video || !g_window_active || vk >= 256u)
        return;
    auto &keyboard = g_active_video->keyboard();
    keyboard.key(vk, down);
    if (down && (vk == '\b' || vk == '\t' || vk == '\r' || vk == 0x1b))
        keyboard.character(static_cast<unsigned char>(vk));
}

void on_core_char_event(unsigned ch) {
    // Menu control keys are handled by KeyDown, even if CoreWindow does not emit text.
    if (g_active_video && g_window_active && ch >= ' ' && ch < 256u) {
        g_active_video->keyboard().character(static_cast<unsigned char>(ch));
    }
}

ComPtr<ABI::Windows::Storage::IStorageFolder> local_folder() {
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

std::filesystem::path local_folder_path() {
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

} // namespace gex::uwp

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED)))
        return 1;

    HString class_name(L"Windows.ApplicationModel.Core.CoreApplication");
    ComPtr<ABI::Windows::ApplicationModel::Core::ICoreApplication> app;
    if (SUCCEEDED(RoGetActivationFactory(class_name.get(), IID_PPV_ARGS(app.put()))) && app) {
        ComPtr<GexFrameworkViewSource> source(new GexFrameworkViewSource());
        app->Run(source.get());
    }

    RoUninitialize();
    return 0;
}
