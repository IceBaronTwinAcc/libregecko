#include "uwp_runtime.h"
#include "shaders.h"

#include "gex/engine/audio_api.h"
#include "gex/engine/globals.h"
#include "gex/engine/render_api.h"
#include "gex/game/globals.h"
#include "gex/game/settings.h"
#include "gex/platform/input.h"
#include "gex/platform/pixel_scaler.h"
#include "gex/platform/video.h"

#include <d3d11.h>
#include <dxgi1_2.h>
#include <xinput.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

extern "C" int gCelDrawInHalfStep;

namespace {

using gex::uwp::ComPtr;

constexpr SHORT kThumbDeadzone = 8000;
constexpr BYTE kTriggerThreshold = 64;

class UwpVideoWindow final : public gex::VideoWindow {
  public:
    UwpVideoWindow() {
        init_d3d();
    }

    ~UwpVideoWindow() override = default;

    bool pump() override {
        if (auto *disp = gex::uwp::core_dispatcher()) {
            disp->ProcessEvents(ABI::Windows::UI::Core::CoreProcessEventsOption_ProcessAllIfPresent);
        }
        int new_w = 0;
        int new_h = 0;
        if (gex::uwp::consume_window_resized(&new_w, &new_h) && new_w > 0 && new_h > 0) {
            resize_swapchain(new_w, new_h);
        }
        return !gex::uwp::window_closed();
    }

    bool present(gex::FrameView frame) override {
        if (!device_ || !context_ || !swapchain_ || !rtv_ || !frame.pixels)
            return false;

        has_frame_ = true;

        const int log_w = frame.width > 0 ? frame.width : width;
        const int log_h = height;
        const bool do_upscale = (upscale_filter_ != GEX_UPSCALE_NONE);
        const int upload_w = do_upscale ? (log_w * 2) : log_w;
        const int upload_h = do_upscale ? (log_h * 2) : log_h;

        if (!ensure_texture(upload_w, upload_h))
            return false;

        pixels_.resize(static_cast<std::size_t>(log_w) * static_cast<std::size_t>(log_h));
        for (int y = 0; y < log_h; ++y) {
            const std::uint16_t *src_row = frame.pixels + static_cast<std::size_t>(y) * frame.pitch;
            std::uint32_t *dst_row = pixels_.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(log_w);
            for (int x = 0; x < log_w; ++x)
                dst_row[x] = 0xFF000000u | gex::frame_rgb(src_row[x]);
        }

        const std::uint32_t *upload_src = pixels_.data();
        if (deband_) {
            deband_pixels_.resize(static_cast<std::size_t>(log_w) * static_cast<std::size_t>(log_h));
            gex::deband_frame(upload_src, log_w, log_h, deband_pixels_.data());
            upload_src = deband_pixels_.data();
        }
        if (do_upscale) {
            upscaled_pixels_.resize(static_cast<std::size_t>(upload_w) * static_cast<std::size_t>(upload_h));
            gex::upscale_2x(upscale_filter_, upload_src, log_w, log_h, upscaled_pixels_.data());
            upload_src = upscaled_pixels_.data();
        }

        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(context_->Map(tex_.get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
            return false;

        auto *dst_base = static_cast<std::uint8_t *>(mapped.pData);
        const std::size_t row_bytes = static_cast<std::size_t>(upload_w) * sizeof(std::uint32_t);
        for (int y = 0; y < upload_h; ++y) {
            std::memcpy(dst_base + static_cast<std::size_t>(y) * mapped.RowPitch,
                        upload_src + static_cast<std::size_t>(y) * static_cast<std::size_t>(upload_w), row_bytes);
        }
        context_->Unmap(tex_.get(), 0);

        draw_and_present(log_w, log_h, upload_w, upload_h);
        if (pending_aspect_sync_ && !gCelDrawInHalfStep) {
            pending_aspect_sync_ = false;
            sync_viewport();
        }
        return true;
    }

    bool present_rgb(gex::RgbFrameView frame) override {
        if (!device_ || !context_ || !swapchain_ || !rtv_ || !frame.pixels || frame.width <= 0 || frame.height <= 0)
            return false;

        const bool do_deband = frame.apply_upscale && deband_;
        const bool do_upscale = frame.apply_upscale && upscale_filter_ != GEX_UPSCALE_NONE;
        const int upload_w = do_upscale ? frame.width * 2 : frame.width;
        const int upload_h = do_upscale ? frame.height * 2 : frame.height;
        if (!ensure_texture(upload_w, upload_h))
            return false;

        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(context_->Map(tex_.get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
            return false;

        const auto *src_base = reinterpret_cast<const std::uint8_t *>(frame.pixels);
        auto *dst_base = static_cast<std::uint8_t *>(mapped.pData);
        if (do_deband || do_upscale) {
            pixels_.resize(static_cast<std::size_t>(frame.width) * static_cast<std::size_t>(frame.height));
            for (int y = 0; y < frame.height; ++y) {
                const auto *src_row =
                    reinterpret_cast<const std::uint32_t *>(src_base + static_cast<std::size_t>(y) * frame.pitch_bytes);
                std::uint32_t *dst_row = pixels_.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(frame.width);
                for (int x = 0; x < frame.width; ++x)
                    dst_row[x] = 0xFF000000u | (src_row[x] & 0x00FFFFFFu);
            }
            const std::uint32_t *upload_src = pixels_.data();
            if (do_deband) {
                deband_pixels_.resize(static_cast<std::size_t>(frame.width) * static_cast<std::size_t>(frame.height));
                gex::deband_frame(upload_src, frame.width, frame.height, deband_pixels_.data());
                upload_src = deband_pixels_.data();
            }
            if (do_upscale) {
                upscaled_pixels_.resize(static_cast<std::size_t>(upload_w) * static_cast<std::size_t>(upload_h));
                gex::upscale_2x(upscale_filter_, upload_src, frame.width, frame.height, upscaled_pixels_.data());
                upload_src = upscaled_pixels_.data();
            }
            const std::size_t row_bytes = static_cast<std::size_t>(upload_w) * sizeof(std::uint32_t);
            for (int y = 0; y < upload_h; ++y) {
                std::memcpy(dst_base + static_cast<std::size_t>(y) * mapped.RowPitch,
                            upload_src + static_cast<std::size_t>(y) * static_cast<std::size_t>(upload_w),
                            row_bytes);
            }
        } else {
            for (int y = 0; y < frame.height; ++y) {
                const auto *src_row =
                    reinterpret_cast<const std::uint32_t *>(src_base + static_cast<std::size_t>(y) * frame.pitch_bytes);
                auto *dst_row =
                    reinterpret_cast<std::uint32_t *>(dst_base + static_cast<std::size_t>(y) * mapped.RowPitch);
                for (int x = 0; x < frame.width; ++x) {
                    dst_row[x] = 0xFF000000u | (src_row[x] & 0x00FFFFFFu);
                }
            }
        }
        context_->Unmap(tex_.get(), 0);

        draw_and_present(frame.width, frame.height, upload_w, upload_h);
        return true;
    }

    void set_aspect_ratio(int mode) override {
        aspect_ratio_ = mode;
        if (has_frame_) {
            pending_aspect_sync_ = true;
        } else {
            sync_viewport();
        }
    }

    void set_scaling_filter(int filter) override {
        if (filter < GEX_SCALING_NEAREST || filter > GEX_SCALING_SHARP_BILINEAR)
            filter = GEX_SCALING_NEAREST;
        scaling_filter_ = filter;
    }

    void set_upscale_filter(int filter) override {
        if (filter < GEX_UPSCALE_NONE || filter > GEX_UPSCALE_2XSAI)
            filter = GEX_UPSCALE_NONE;
        upscale_filter_ = filter;
    }

    void set_deband(int enabled) override {
        deband_ = (enabled != 0);
    }

    void set_image_fit(int fit) override {
        if (fit < GEX_IMAGE_FIT_FIT || fit > GEX_IMAGE_FIT_INTEGER)
            fit = GEX_IMAGE_FIT_FIT;
        image_fit_ = fit;
    }

    void set_vsync(int enabled) override {
        vsync_ = (enabled != 0);
    }

    gex::InputFrame read_actions(bool sample_primary) override {
        gex::InputFrame frame = gex::VideoWindow::read_actions(sample_primary);

        XINPUT_STATE xs{};
        if (XInputGetState(0, &xs) == ERROR_SUCCESS) {
            const WORD btn = xs.Gamepad.wButtons;
            const WORD pressed = static_cast<WORD>(btn & ~prev_buttons_);
            prev_buttons_ = btn;

            const bool up = (btn & XINPUT_GAMEPAD_DPAD_UP) != 0 || xs.Gamepad.sThumbLY > kThumbDeadzone;
            const bool down = (btn & XINPUT_GAMEPAD_DPAD_DOWN) != 0 || xs.Gamepad.sThumbLY < -kThumbDeadzone;
            const bool left = (btn & XINPUT_GAMEPAD_DPAD_LEFT) != 0 || xs.Gamepad.sThumbLX < -kThumbDeadzone;
            const bool right = (btn & XINPUT_GAMEPAD_DPAD_RIGHT) != 0 || xs.Gamepad.sThumbLX > kThumbDeadzone;

            std::uint32_t bits = 0;
            if (up)
                bits |= gex::action(gex::Action::Up);
            if (down)
                bits |= gex::action(gex::Action::Down);
            if (left)
                bits |= gex::action(gex::Action::Left);
            if (right)
                bits |= gex::action(gex::Action::Right);
            if (btn & XINPUT_GAMEPAD_A)
                bits |= gex::action(gex::Action::Jump);
            if (btn & XINPUT_GAMEPAD_X)
                bits |= gex::action(gex::Action::Whip);
            if (btn & XINPUT_GAMEPAD_B)
                bits |= gex::action(gex::Action::Lash);
            if ((btn & XINPUT_GAMEPAD_Y) || xs.Gamepad.bRightTrigger > kTriggerThreshold ||
                (btn & XINPUT_GAMEPAD_RIGHT_SHOULDER)) {
                bits |= gex::action(gex::Action::Run);
            }
            if (xs.Gamepad.bLeftTrigger > kTriggerThreshold || (btn & XINPUT_GAMEPAD_LEFT_SHOULDER))
                bits |= gex::action(gex::Action::AlternateLash);

            if (sample_primary)
                frame.primary |= bits;

            const bool stick_up = xs.Gamepad.sThumbLY > kThumbDeadzone;
            const bool stick_down = xs.Gamepad.sThumbLY < -kThumbDeadzone;
            const bool stick_left = xs.Gamepad.sThumbLX < -kThumbDeadzone;
            const bool stick_right = xs.Gamepad.sThumbLX > kThumbDeadzone;

            if ((pressed & XINPUT_GAMEPAD_DPAD_UP) || (stick_up && !prev_stick_up_))
                frame.direction = gex::MenuDirection::Up;
            else if ((pressed & XINPUT_GAMEPAD_DPAD_DOWN) || (stick_down && !prev_stick_down_))
                frame.direction = gex::MenuDirection::Down;
            else if ((pressed & XINPUT_GAMEPAD_DPAD_LEFT) || (stick_left && !prev_stick_left_))
                frame.direction = gex::MenuDirection::Left;
            else if ((pressed & XINPUT_GAMEPAD_DPAD_RIGHT) || (stick_right && !prev_stick_right_))
                frame.direction = gex::MenuDirection::Right;

            prev_stick_up_ = stick_up;
            prev_stick_down_ = stick_down;
            prev_stick_left_ = stick_left;
            prev_stick_right_ = stick_right;

            if (pressed & XINPUT_GAMEPAD_START) {
                const bool in_gameplay_level = gGameLevelFlowState == 1 && !gDemoShowing &&
                                               !gLevelM1EnterLevelStateFlag &&
                                               (gCurrentLevelIndex < 63 || gCurrentLevelIndex > 69);
                if (gGraphicsRedrawRequested != 0 && gMusicPlaybackPaused != 0) {
                    gGraphicsRedrawRequested = 0;
                    gMusicPlaybackPaused = 0;
                } else if (in_gameplay_level && gGraphicsRedrawRequested == 0) {
                    gGraphicsRedrawRequested = 1;
                    gMusicPlaybackPaused = 1;
                } else {
                    frame.character = 0x1b;
                }
            } else if (pressed & XINPUT_GAMEPAD_BACK) {
                frame.character = 0x1b;
            } else if (pressed & XINPUT_GAMEPAD_A) {
                frame.character = '\r';
            }
        } else {
            prev_buttons_ = 0;
            prev_stick_up_ = prev_stick_down_ = prev_stick_left_ = prev_stick_right_ = false;
        }

        return frame;
    }

  private:
    bool init_d3d() {
        auto *cw = gex::uwp::core_window();
        if (!cw)
            return false;

        gex::uwp::get_window_pixel_size(&backbuffer_w_, &backbuffer_h_);
        if (backbuffer_w_ <= 0)
            backbuffer_w_ = 1920;
        if (backbuffer_h_ <= 0)
            backbuffer_h_ = 1080;

        static const D3D_FEATURE_LEVEL levels[] = {
            D3D_FEATURE_LEVEL_11_1,
            D3D_FEATURE_LEVEL_11_0,
            D3D_FEATURE_LEVEL_10_1,
            D3D_FEATURE_LEVEL_10_0,
        };
        UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
        HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, levels,
                                       static_cast<UINT>(std::size(levels)), D3D11_SDK_VERSION, device_.put(),
                                       nullptr, context_.put());
        if (FAILED(hr)) {
            hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags, levels,
                                   static_cast<UINT>(std::size(levels)), D3D11_SDK_VERSION, device_.put(), nullptr,
                                   context_.put());
            if (FAILED(hr))
                return false;
        }

        ComPtr<IDXGIDevice1> dxgi_device;
        if (FAILED(device_->QueryInterface(IID_PPV_ARGS(dxgi_device.put()))))
            return false;
        ComPtr<IDXGIAdapter> adapter;
        if (FAILED(dxgi_device->GetAdapter(adapter.put())))
            return false;
        ComPtr<IDXGIFactory2> factory;
        if (FAILED(adapter->GetParent(IID_PPV_ARGS(factory.put()))))
            return false;

        DXGI_SWAP_CHAIN_DESC1 desc{};
        desc.Width = static_cast<UINT>(backbuffer_w_);
        desc.Height = static_cast<UINT>(backbuffer_h_);
        desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        desc.BufferCount = 2;
        desc.Scaling = DXGI_SCALING_STRETCH;
        desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
        desc.AlphaMode = DXGI_ALPHA_MODE_IGNORE;

        if (FAILED(factory->CreateSwapChainForCoreWindow(device_.get(), cw, &desc, nullptr, swapchain_.put())))
            return false;

        if (!create_rtv())
            return false;

        if (FAILED(device_->CreateVertexShader(gex::uwp::kFullscreenVsDxbc, sizeof(gex::uwp::kFullscreenVsDxbc),
                                               nullptr, vs_.put())))
            return false;
        if (FAILED(device_->CreatePixelShader(gex::uwp::kFullscreenPsDxbc, sizeof(gex::uwp::kFullscreenPsDxbc), nullptr,
                                              ps_.put())))
            return false;

        D3D11_SAMPLER_DESC samp{};
        samp.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
        samp.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
        samp.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        samp.ComparisonFunc = D3D11_COMPARISON_NEVER;
        samp.MaxLOD = D3D11_FLOAT32_MAX;

        samp.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
        if (FAILED(device_->CreateSamplerState(&samp, samp_point_.put())))
            return false;

        samp.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        if (FAILED(device_->CreateSamplerState(&samp, samp_linear_.put())))
            return false;

        sync_viewport();
        return true;
    }

    void sync_viewport() {
        if (backbuffer_w_ <= 0 || backbuffer_h_ <= 0)
            return;
        const int target_w = gex_renderer_configured_width(backbuffer_w_, backbuffer_h_);
        gex_renderer_set_viewport_width(target_w);
    }

    bool create_rtv() {
        rtv_.reset();
        ComPtr<ID3D11Texture2D> backbuffer;
        if (FAILED(swapchain_->GetBuffer(0, IID_PPV_ARGS(backbuffer.put()))))
            return false;
        return SUCCEEDED(device_->CreateRenderTargetView(backbuffer.get(), nullptr, rtv_.put()));
    }

    void resize_swapchain(int new_w, int new_h) {
        if (!swapchain_ || !context_ || (new_w == backbuffer_w_ && new_h == backbuffer_h_))
            return;
        context_->OMSetRenderTargets(0, nullptr, nullptr);
        rtv_.reset();
        if (SUCCEEDED(swapchain_->ResizeBuffers(2, static_cast<UINT>(new_w), static_cast<UINT>(new_h),
                                                DXGI_FORMAT_B8G8R8A8_UNORM, 0))) {
            backbuffer_w_ = new_w;
            backbuffer_h_ = new_h;
            create_rtv();
            sync_viewport();
        }
    }

    bool ensure_texture(int w, int h) {
        if (tex_ && srv_ && tex_w_ == w && tex_h_ == h)
            return true;
        tex_.reset();
        srv_.reset();

        D3D11_TEXTURE2D_DESC td{};
        td.Width = static_cast<UINT>(w);
        td.Height = static_cast<UINT>(h);
        td.MipLevels = 1;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DYNAMIC;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        td.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

        if (FAILED(device_->CreateTexture2D(&td, nullptr, tex_.put())))
            return false;
        if (FAILED(device_->CreateShaderResourceView(tex_.get(), nullptr, srv_.put())))
            return false;
        tex_w_ = w;
        tex_h_ = h;
        return true;
    }

    bool ensure_sharp_target(int w, int h) {
        if (sharp_tex_ && sharp_rtv_ && sharp_srv_ && sharp_w_ == w && sharp_h_ == h)
            return true;
        sharp_tex_.reset();
        sharp_rtv_.reset();
        sharp_srv_.reset();

        D3D11_TEXTURE2D_DESC td{};
        td.Width = static_cast<UINT>(w);
        td.Height = static_cast<UINT>(h);
        td.MipLevels = 1;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

        if (FAILED(device_->CreateTexture2D(&td, nullptr, sharp_tex_.put())))
            return false;
        if (FAILED(device_->CreateRenderTargetView(sharp_tex_.get(), nullptr, sharp_rtv_.put())))
            return false;
        if (FAILED(device_->CreateShaderResourceView(sharp_tex_.get(), nullptr, sharp_srv_.put())))
            return false;
        sharp_w_ = w;
        sharp_h_ = h;
        return true;
    }

    void draw_and_present(int log_w, int log_h, int src_w, int src_h) {
        const gex::FitRect fit = gex::compute_image_fit_rect(log_w, log_h, backbuffer_w_, backbuffer_h_, image_fit_);

        context_->IASetInputLayout(nullptr);
        context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        context_->VSSetShader(vs_.get(), nullptr, 0);
        context_->PSSetShader(ps_.get(), nullptr, 0);

        ID3D11ShaderResourceView *final_srv = srv_.get();
        ID3D11SamplerState *final_samp =
            (scaling_filter_ == GEX_SCALING_BILINEAR) ? samp_linear_.get() : samp_point_.get();
        ID3D11ShaderResourceView *null_srv = nullptr;

        if (scaling_filter_ == GEX_SCALING_SHARP_BILINEAR && src_w > 0 && src_h > 0) {
            const gex::SharpPrescale pre = gex::compute_sharp_bilinear_scale(src_w, src_h, fit.w, fit.h);
            if ((pre.sx > 1 || pre.sy > 1) && ensure_sharp_target(src_w * pre.sx, src_h * pre.sy)) {
                ID3D11RenderTargetView *mid_rtv = sharp_rtv_.get();
                context_->OMSetRenderTargets(1, &mid_rtv, nullptr);
                D3D11_VIEWPORT mid_vp{};
                mid_vp.TopLeftX = 0.0f;
                mid_vp.TopLeftY = 0.0f;
                mid_vp.Width = static_cast<float>(sharp_w_);
                mid_vp.Height = static_cast<float>(sharp_h_);
                mid_vp.MinDepth = 0.0f;
                mid_vp.MaxDepth = 1.0f;
                context_->RSSetViewports(1, &mid_vp);

                ID3D11ShaderResourceView *src_srv = srv_.get();
                ID3D11SamplerState *pt_samp = samp_point_.get();
                context_->PSSetShaderResources(0, 1, &src_srv);
                context_->PSSetSamplers(0, 1, &pt_samp);
                context_->Draw(3, 0);
                context_->PSSetShaderResources(0, 1, &null_srv);

                final_srv = sharp_srv_.get();
            }
            final_samp = samp_linear_.get();
        }

        const float clear_color[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        ID3D11RenderTargetView *rtv = rtv_.get();
        context_->OMSetRenderTargets(1, &rtv, nullptr);
        context_->ClearRenderTargetView(rtv, clear_color);

        D3D11_VIEWPORT vp{};
        vp.TopLeftX = static_cast<float>(fit.x);
        vp.TopLeftY = static_cast<float>(fit.y);
        vp.Width = static_cast<float>(fit.w);
        vp.Height = static_cast<float>(fit.h);
        vp.MinDepth = 0.0f;
        vp.MaxDepth = 1.0f;
        context_->RSSetViewports(1, &vp);

        context_->PSSetShaderResources(0, 1, &final_srv);
        context_->PSSetSamplers(0, 1, &final_samp);

        context_->Draw(3, 0);

        context_->PSSetShaderResources(0, 1, &null_srv);

        swapchain_->Present(vsync_ ? 1 : 0, 0);
    }

    ComPtr<ID3D11Device> device_;
    ComPtr<ID3D11DeviceContext> context_;
    ComPtr<IDXGISwapChain1> swapchain_;
    ComPtr<ID3D11RenderTargetView> rtv_;
    ComPtr<ID3D11VertexShader> vs_;
    ComPtr<ID3D11PixelShader> ps_;
    ComPtr<ID3D11SamplerState> samp_point_;
    ComPtr<ID3D11SamplerState> samp_linear_;
    ComPtr<ID3D11Texture2D> tex_;
    ComPtr<ID3D11ShaderResourceView> srv_;
    ComPtr<ID3D11Texture2D> sharp_tex_;
    ComPtr<ID3D11RenderTargetView> sharp_rtv_;
    ComPtr<ID3D11ShaderResourceView> sharp_srv_;

    int backbuffer_w_{1920};
    int backbuffer_h_{1080};
    int tex_w_{0};
    int tex_h_{0};
    int sharp_w_{0};
    int sharp_h_{0};
    int aspect_ratio_{GEX_ASPECT_DISPLAY};
    int scaling_filter_{GEX_SCALING_NEAREST};
    int upscale_filter_{GEX_UPSCALE_NONE};
    bool deband_{false};
    int image_fit_{GEX_IMAGE_FIT_FIT};
    bool vsync_{true};
    bool has_frame_{false};
    bool pending_aspect_sync_{false};
    std::vector<std::uint32_t> pixels_;
    std::vector<std::uint32_t> deband_pixels_;
    std::vector<std::uint32_t> upscaled_pixels_;

    WORD prev_buttons_{0};
    bool prev_stick_up_{false};
    bool prev_stick_down_{false};
    bool prev_stick_left_{false};
    bool prev_stick_right_{false};
};

} // namespace

namespace gex {

std::unique_ptr<VideoWindow> VideoWindow::create() {
    return std::make_unique<UwpVideoWindow>();
}

} // namespace gex

extern "C" bool gex_platform_show_error_dialog(int type, const char *text) {
    (void)type;
    const std::wstring msg = gex::uwp::utf8_to_wide(text ? text : "Unknown error");
    gex::uwp::show_message_dialog(L"Gex", msg, false);
    return true;
}

extern "C" bool gex_platform_read_joystick(unsigned id, GexJoystickState *out) {
    if (!out || id >= 4)
        return false;
    XINPUT_STATE xs{};
    if (XInputGetState(id, &xs) != ERROR_SUCCESS)
        return false;

    const auto to_axis = [](SHORT v) -> std::uint32_t {
        const int scaled = (static_cast<int>(v) + 32768);
        return static_cast<std::uint32_t>(std::clamp(scaled, 0, 65535));
    };

    out->x = to_axis(xs.Gamepad.sThumbLX);
    out->y = to_axis(static_cast<SHORT>(std::clamp(-static_cast<int>(xs.Gamepad.sThumbLY), -32768, 32767)));
    if (xs.Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_LEFT)
        out->x = 0;
    else if (xs.Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_RIGHT)
        out->x = 65535;
    if (xs.Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_UP)
        out->y = 0;
    else if (xs.Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_DOWN)
        out->y = 65535;

    std::uint32_t buttons = 0;
    if (xs.Gamepad.wButtons & XINPUT_GAMEPAD_A)
        buttons |= 0x01u;
    if (xs.Gamepad.wButtons & XINPUT_GAMEPAD_X)
        buttons |= 0x02u;
    if (xs.Gamepad.wButtons & XINPUT_GAMEPAD_B)
        buttons |= 0x04u;
    if ((xs.Gamepad.wButtons & XINPUT_GAMEPAD_Y) || xs.Gamepad.bRightTrigger > kTriggerThreshold)
        buttons |= 0x08u;
    if (xs.Gamepad.bLeftTrigger > kTriggerThreshold)
        buttons |= 0x10u;
    if (xs.Gamepad.wButtons & XINPUT_GAMEPAD_START)
        buttons |= 0x20u;
    out->buttons = buttons;
    return true;
}
