#include "renderer.h"
#include "gex/engine/graphics_storage.h"
#include "gex/engine/render_api.h"
#include "gex/engine/render_commands.h"
#include "gex/engine/perf_overlay.h"
#include "gex/engine/tile_packet_links.h"
#include "gex/game/settings.h"
#include "gex/platform/pixel_scaler.h"
#include "gex/platform/timer.h"

#include <SDL.h>
#include <SDL_syswm.h>
#include <bgfx/bgfx.h>
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#include <emscripten/html5.h>
#endif

#include <algorithm>
#include <array>
#include <cstring>
#include <limits>
#include <optional>
#include <type_traits>
#include <vector>

#ifdef GEX_BGFX_SHADER_ESSL
#include "essl/vs_draw.h"
#include "essl/vs_screen.h"
#include "essl/fs_draw.h"
#include "essl/fs_copy.h"
#include "essl/fs_present.h"
#include "essl/fs_filter.h"
#include "essl/fs_xbrz_mask.h"
#endif
#ifdef GEX_BGFX_SHADER_DX11
#include "dx11/vs_draw.h"
#include "dx11/vs_screen.h"
#include "dx11/fs_draw.h"
#include "dx11/fs_copy.h"
#include "dx11/fs_present.h"
#include "dx11/fs_filter.h"
#include "dx11/fs_xbrz_mask.h"
#endif
#ifdef GEX_BGFX_SHADER_METAL
#include "metal/vs_draw.h"
#include "metal/vs_screen.h"
#include "metal/fs_draw.h"
#include "metal/fs_copy.h"
#include "metal/fs_present.h"
#include "metal/fs_filter.h"
#include "metal/fs_xbrz_mask.h"
#endif
#ifdef GEX_BGFX_SHADER_GLSL
#include "glsl/vs_draw.h"
#include "glsl/vs_screen.h"
#include "glsl/fs_draw.h"
#include "glsl/fs_copy.h"
#include "glsl/fs_present.h"
#include "glsl/fs_filter.h"
#include "glsl/fs_xbrz_mask.h"
#endif
#ifdef GEX_BGFX_SHADER_SPIRV
#include "spirv/vs_draw.h"
#include "spirv/vs_screen.h"
#include "spirv/fs_draw.h"
#include "spirv/fs_copy.h"
#include "spirv/fs_present.h"
#include "spirv/fs_filter.h"
#include "spirv/fs_xbrz_mask.h"
#endif

namespace gex {
namespace {

constexpr auto point_sampler = BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP | BGFX_SAMPLER_MIN_POINT |
                               BGFX_SAMPLER_MAG_POINT | BGFX_SAMPLER_MIP_POINT;
constexpr auto linear_sampler = BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
constexpr auto color_write = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A;

struct ShaderBinary {
    const std::uint8_t *data;
    std::uint32_t size;
};

struct ShaderSet {
    ShaderBinary vertex;
    ShaderBinary screen_vertex;
    std::array<ShaderBinary, 5> fragments;
};

#define GEX_SHADER_BINARY(name, profile)                                                                               \
    ShaderBinary {                                                                                                     \
        name##_##profile, sizeof(name##_##profile)                                                                     \
    }
#define GEX_SHADER_SET(profile)                                                                                        \
    static const ShaderSet profile{GEX_SHADER_BINARY(vs_draw, profile),                                                \
                                   GEX_SHADER_BINARY(vs_screen, profile),                                              \
                                   {{GEX_SHADER_BINARY(fs_draw, profile), GEX_SHADER_BINARY(fs_copy, profile),         \
                                     GEX_SHADER_BINARY(fs_present, profile), GEX_SHADER_BINARY(fs_filter, profile),    \
                                     GEX_SHADER_BINARY(fs_xbrz_mask, profile)}}};                                      \
    return &profile

const ShaderSet *shader_set(GraphicsApi api) {
    switch (api) {
#ifdef GEX_BGFX_SHADER_ESSL
    case GraphicsApi::opengles:
    case GraphicsApi::webgl2: {
        GEX_SHADER_SET(essl);
    }
#endif
#ifdef GEX_BGFX_SHADER_DX11
    case GraphicsApi::direct3d11:
    case GraphicsApi::direct3d12: {
        GEX_SHADER_SET(dx11);
    }
#endif
#ifdef GEX_BGFX_SHADER_METAL
    case GraphicsApi::metal: {
        GEX_SHADER_SET(metal);
    }
#endif
#ifdef GEX_BGFX_SHADER_GLSL
    case GraphicsApi::opengl: {
        GEX_SHADER_SET(glsl);
    }
#endif
#ifdef GEX_BGFX_SHADER_SPIRV
    case GraphicsApi::vulkan: {
        GEX_SHADER_SET(spirv);
    }
#endif
    default:
        return nullptr;
    }
}

#undef GEX_SHADER_SET
#undef GEX_SHADER_BINARY

bgfx::RendererType::Enum renderer_type(GraphicsApi api) {
    switch (api) {
    case GraphicsApi::opengl:
        return bgfx::RendererType::OpenGL;
    case GraphicsApi::opengles:
    case GraphicsApi::webgl2:
        return bgfx::RendererType::OpenGLES;
    case GraphicsApi::vulkan:
        return bgfx::RendererType::Vulkan;
    case GraphicsApi::metal:
        return bgfx::RendererType::Metal;
    case GraphicsApi::direct3d11:
        return bgfx::RendererType::Direct3D11;
    case GraphicsApi::direct3d12:
        return bgfx::RendererType::Direct3D12;
    default:
        return bgfx::RendererType::Count;
    }
}

bool required_capabilities(const bgfx::Caps &caps) {
    const auto sampled = BGFX_CAPS_FORMAT_TEXTURE_2D | BGFX_CAPS_FORMAT_TEXTURE_2D_EMULATED;
    return caps.limits.maxTextureSize >= 2048 && caps.limits.maxTextureSamplers >= 5 && caps.limits.maxViews >= 16 &&
           caps.limits.maxVertexAttributes >= 5 && (caps.formats[bgfx::TextureFormat::RG8] & sampled) != 0 &&
           (caps.formats[bgfx::TextureFormat::RGBA8] & sampled) != 0 &&
           (caps.formats[bgfx::TextureFormat::RGBA8] & BGFX_CAPS_FORMAT_TEXTURE_FRAMEBUFFER) != 0;
}

struct Vertex {
    float x, y, u, v;
};

struct DrawVertex {
    Vertex position;
    std::array<float, 4> material;
    std::array<std::uint8_t, 4> color;
    std::array<float, 4> bounds;
};

static_assert(sizeof(Vertex) == 16 && sizeof(DrawVertex) == 52);

struct Surface {
    bgfx::FrameBufferHandle framebuffer = BGFX_INVALID_HANDLE;
    bgfx::TextureHandle texture = BGFX_INVALID_HANDLE;
    int width{}, height{};

    void destroy() {
        if (bgfx::isValid(framebuffer))
            bgfx::destroy(framebuffer);
        framebuffer = BGFX_INVALID_HANDLE;
        texture = BGFX_INVALID_HANDLE;
        width = height = 0;
    }

    bool ensure(int w, int h) {
        if (w == width && h == height && bgfx::isValid(texture))
            return true;
        const int maximum = static_cast<int>(bgfx::getCaps()->limits.maxTextureSize);
        if (w <= 0 || h <= 0 || w > maximum || h > maximum ||
            static_cast<std::uint64_t>(w) * h > std::numeric_limits<int>::max() / 4)
            return false;
        destroy();
        texture = bgfx::createTexture2D(w, h, false, 1, bgfx::TextureFormat::RGBA8, BGFX_TEXTURE_RT | point_sampler);
        if (!bgfx::isValid(texture))
            return false;
        framebuffer = bgfx::createFrameBuffer(1, &texture, true);
        if (!bgfx::isValid(framebuffer)) {
            bgfx::destroy(texture);
            texture = BGFX_INVALID_HANDLE;
            return false;
        }
        width = w;
        height = h;
        return true;
    }
};

struct Draw {
    std::array<Vertex, 4> vertices{};
    std::uint16_t tpage{}, clut{};
    std::uint8_t red{}, green{}, blue{}, opacity{255};
    std::int16_t step_dx{}, step_dy{};
    bool textured{}, semi{}, quad{}, continuous_uv{};
};

// Keep retained/recovery draws compact; expand material attributes only for GPU submission.
static_assert(sizeof(Draw) == 80);

bool batchable(const Draw &draw) {
    return (!draw.quad || draw.continuous_uv) && !draw.semi && draw.opacity == 255;
}

std::array<DrawVertex, 4> draw_vertices(const std::array<Vertex, 4> &positions, const Draw &draw) {
    std::array<float, 4> bounds{};
    if (draw.continuous_uv) {
        bounds = {std::min({draw.vertices[0].u, draw.vertices[1].u, draw.vertices[2].u, draw.vertices[3].u}),
                  std::min({draw.vertices[0].v, draw.vertices[1].v, draw.vertices[2].v, draw.vertices[3].v}),
                  std::max({draw.vertices[0].u, draw.vertices[1].u, draw.vertices[2].u, draw.vertices[3].u}) - 1,
                  std::max({draw.vertices[0].v, draw.vertices[1].v, draw.vertices[2].v, draw.vertices[3].v}) - 1};
        bounds[2] = std::max(bounds[0], bounds[2]);
        bounds[3] = std::max(bounds[1], bounds[3]);
    }
    const std::array<float, 4> material{static_cast<float>(draw.tpage), static_cast<float>(draw.clut),
                                        draw.textured ? (draw.continuous_uv ? 3.0f : (draw.quad ? 2.0f : 1.0f)) : 0.0f,
                                        static_cast<float>(draw.opacity)};
    const std::array<std::uint8_t, 4> color{draw.red, draw.green, draw.blue,
                                            static_cast<std::uint8_t>(draw.semi ? 255 : 0)};
    std::array<DrawVertex, 4> vertices;
    for (unsigned i = 0; i < vertices.size(); ++i)
        vertices[i] = {positions[i], material, color, bounds};
    return vertices;
}

std::array<Vertex, 4> positioned_vertices(const Draw &draw, bool half_step) {
    auto vertices = draw.vertices;
    if (!half_step)
        for (auto &vertex : vertices) {
            vertex.x += draw.step_dx;
            vertex.y += draw.step_dy;
        }
    return vertices;
}

bool outside_clip(const std::array<Vertex, 4> &vertices, int left, int right, int height) {
    const auto &a = vertices[0], &b = vertices[1], &c = vertices[2], &d = vertices[3];
    // Legacy scanline quads can cover their maximum X edge.
    return std::max({a.x, b.x, c.x, d.x}) < left || std::min({a.x, b.x, c.x, d.x}) >= right ||
           std::max({a.y, b.y, c.y, d.y}) < 0 || std::min({a.y, b.y, c.y, d.y}) >= height;
}

struct DrawBounds {
    float left, top, right, bottom;

    bool overlaps(const DrawBounds &other) const {
        return left < other.right && other.left < right && top < other.bottom && other.top < bottom;
    }
};

struct PerformanceLine {
    bgfx::DynamicVertexBufferHandle buffer = BGFX_INVALID_HANDLE;
    std::vector<Vertex> vertices;
    std::array<char, sizeof(PerfOverlaySnapshot::line1)> text{};
    std::array<unsigned, 2> first{}, count{};
};

DrawBounds draw_bounds(const std::array<Vertex, 4> &vertices, int left, int right, int height) {
    const auto &a = vertices[0], &b = vertices[1], &c = vertices[2], &d = vertices[3];
    // Include the maximum edge used by legacy scanline quads.
    return {std::max(static_cast<float>(left), std::min({a.x, b.x, c.x, d.x})),
            std::max(0.0f, std::min({a.y, b.y, c.y, d.y})),
            std::min(static_cast<float>(right), std::max({a.x, b.x, c.x, d.x}) + 1),
            std::min(static_cast<float>(height), std::max({a.y, b.y, c.y, d.y}) + 1)};
}

std::array<Vertex, 4> rectangle(double x, double y, double w, double h, double u0 = 0, double v0 = 0, double u1 = 1,
                                double v1 = 1) {
    const auto vertex = [](double x, double y, double u, double v) {
        return Vertex{static_cast<float>(x), static_cast<float>(y), static_cast<float>(u), static_cast<float>(v)};
    };
    return {{vertex(x, y, u0, v0), vertex(x + w, y, u1, v0), vertex(x, y + h, u0, v1), vertex(x + w, y + h, u1, v1)}};
}

bgfx::ProgramHandle program(const ShaderBinary &vertex_binary, const ShaderBinary &fragment) {
    const auto vertex = bgfx::createShader(bgfx::copy(vertex_binary.data, vertex_binary.size));
    const auto pixel = bgfx::createShader(bgfx::copy(fragment.data, fragment.size));
    if (!bgfx::isValid(vertex) || !bgfx::isValid(pixel)) {
        if (bgfx::isValid(vertex))
            bgfx::destroy(vertex);
        if (bgfx::isValid(pixel))
            bgfx::destroy(pixel);
        return BGFX_INVALID_HANDLE;
    }
    return bgfx::createProgram(vertex, pixel, true);
}

class Renderer final : public BgfxRenderer {
  public:
    Renderer(SDL_Window *window, GraphicsApi api) : window_(window), api_(api), vram_(vram_pitch * vram_height, 0) {}

    GraphicsApi graphics_api() const override {
        return api_;
    }

    ~Renderer() override {
#ifdef __EMSCRIPTEN__
        emscripten_set_webglcontextlost_callback("#canvas", nullptr, false, nullptr);
        emscripten_set_webglcontextrestored_callback("#canvas", nullptr, false, nullptr);
#endif
        if (active_renderer() == this)
            bind_renderer(nullptr);
        shutdown();
#ifdef __APPLE__
        if (metal_view_)
            SDL_Metal_DestroyView(metal_view_);
#endif
    }

    bool open() {
        const auto *shaders = shader_set(api_);
        if (!shaders)
            return false;
        bgfx::Init init;
        init.type = renderer_type(api_);
        init.fallback = false;
        SDL_GetWindowSize(window_, &out_width_, &out_height_);
        init.swapChain.width = std::max(1, out_width_);
        init.swapChain.height = std::max(1, out_height_);
        init.swapChain.formatDepthStencil = bgfx::TextureFormat::Count;
        init.videoDecode = false;
#ifdef __EMSCRIPTEN__
        init.swapChain.nwh = const_cast<char *>("#canvas");
#else
        SDL_SysWMinfo info{};
        SDL_VERSION(&info.version);
        if (!SDL_GetWindowWMInfo(window_, &info))
            return false;
#ifdef GEX_UWP
        if (info.subsystem != SDL_SYSWM_WINRT || !info.info.winrt.window)
            return false;
        init.swapChain.nwh = info.info.winrt.window;
#elif defined(_WIN32)
        init.swapChain.nwh = info.info.win.window;
#elif defined(__ANDROID__)
        if (info.subsystem != SDL_SYSWM_ANDROID || !info.info.android.window)
            return false;
        init.swapChain.nwh = info.info.android.window;
#elif defined(__APPLE__)
        if (api_ == GraphicsApi::metal) {
            if (!metal_view_)
                metal_view_ = SDL_Metal_CreateView(window_);
            if (!metal_view_)
                return false;
            init.swapChain.nwh = SDL_Metal_GetLayer(metal_view_);
        } else {
            init.swapChain.nwh = info.info.cocoa.window;
        }
#else
        if (info.subsystem == SDL_SYSWM_X11) {
            init.swapChain.nwh = reinterpret_cast<void *>(static_cast<std::uintptr_t>(info.info.x11.window));
            init.swapChain.ndt = info.info.x11.display;
        }
#ifdef SDL_VIDEO_DRIVER_WAYLAND
        else if (info.subsystem == SDL_SYSWM_WAYLAND) {
            init.platformData.type = bgfx::NativeWindowHandleType::Wayland;
            init.swapChain.nwh = info.info.wl.surface;
            init.swapChain.ndt = info.info.wl.display;
        }
#endif
        else
            return false;
#endif
#endif
        init.reset = reset_flags();
        swap_chain_ = init.swapChain;
        if (!bgfx::init(init))
            return false;
        initialized_ = true;
        const auto &caps = *bgfx::getCaps();
        if (!required_capabilities(caps))
            return false;
        if (!(caps.formats[swap_chain_.formatColor] & BGFX_CAPS_FORMAT_TEXTURE_BACKBUFFER) &&
            (caps.formats[bgfx::TextureFormat::RGBA8] & BGFX_CAPS_FORMAT_TEXTURE_BACKBUFFER))
            swap_chain_.formatColor = bgfx::TextureFormat::RGBA8;
        origin_bottom_left_ = caps.originBottomLeft;
        layout_.begin()
            .add(bgfx::Attrib::Position, 2, bgfx::AttribType::Float)
            .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
            .end();
        draw_layout_.begin()
            .add(bgfx::Attrib::Position, 2, bgfx::AttribType::Float)
            .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
            .add(bgfx::Attrib::TexCoord1, 4, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
            .add(bgfx::Attrib::TexCoord2, 4, bgfx::AttribType::Float)
            .end();
        for (unsigned i = 0; i < programs_.size(); ++i)
            programs_[i] = program(i == 0 ? shaders->vertex : shaders->screen_vertex, shaders->fragments[i]);
        for (const auto handle : programs_)
            if (!bgfx::isValid(handle))
                return false;
        const char *names[]{"s_frame", "s_second", "s_vram", "s_backdrop", "s_mask"};
        for (unsigned i = 0; i < samplers_.size(); ++i)
            samplers_[i] = bgfx::createUniform(names[i], bgfx::UniformType::Sampler);
        frame_uniform_ = bgfx::createUniform("u_frame", bgfx::UniformType::Vec4);
        effect_uniform_ = bgfx::createUniform("u_effect", bgfx::UniformType::Vec4);
        color_uniform_ = bgfx::createUniform("u_color", bgfx::UniformType::Vec4);
        material_uniform_ = bgfx::createUniform("u_material", bgfx::UniformType::Vec4, 2);
        backdrop_uniform_ = bgfx::createUniform("u_backdrop", bgfx::UniformType::Vec4);
        for (const auto sampler : samplers_)
            if (!bgfx::isValid(sampler))
                return false;
        for (const auto uniform :
             {frame_uniform_, effect_uniform_, color_uniform_, material_uniform_, backdrop_uniform_})
            if (!bgfx::isValid(uniform))
                return false;
        vram_texture_ =
            bgfx::createTexture2D(vram_pitch, vram_height, false, 1, bgfx::TextureFormat::RG8, point_sampler);
        const std::uint32_t zero = 0;
        dummy_texture_ = bgfx::createTexture2D(1, 1, false, 1, bgfx::TextureFormat::RGBA8, point_sampler,
                                               bgfx::copy(&zero, sizeof(zero)));
        invalidate_vram();
#ifdef __EMSCRIPTEN__
        emscripten_set_webglcontextlost_callback("#canvas", this, false, context_lost);
        emscripten_set_webglcontextrestored_callback("#canvas", this, false, context_restored);
#endif
        return bgfx::isValid(vram_texture_) && bgfx::isValid(dummy_texture_);
    }

    bool upload_vram(Rect16 rect, const void *pixels, VramPixelEncoding encoding) override {
        if (!pixels || rect.x < 0 || rect.y < 0 || rect.w <= 0 || rect.h <= 0 || rect.x + rect.w > vram_pitch ||
            rect.y + rect.h > vram_height)
            return false;
        const auto *source = static_cast<const std::uint8_t *>(pixels);
        for (int y = 0; y < rect.h; ++y)
            for (int x = 0; x < rect.w; ++x) {
                const auto *word = source + (y * rect.w + x) * 2;
                std::uint16_t value;
                if (encoding == VramPixelEncoding::little_endian)
                    value = word[0] | (word[1] << 8);
                else
                    std::memcpy(&value, word, sizeof(value));
                vram_[(rect.y + y) * vram_pitch + rect.x + x] = value;
            }
        vram_dirty_left_ = std::min(vram_dirty_left_, static_cast<int>(rect.x));
        vram_dirty_top_ = std::min(vram_dirty_top_, static_cast<int>(rect.y));
        vram_dirty_right_ = std::max(vram_dirty_right_, rect.x + rect.w);
        vram_dirty_bottom_ = std::max(vram_dirty_bottom_, rect.y + rect.h);
        recovery_vram_dirty_ = true;
        return true;
    }

    void reset_vram() override {
        // Cache invalidation must not erase uploaded words whose sources have already been freed.
        invalidate_vram();
    }

    bool uses_direct_submission() const override {
        return true;
    }
    void set_viewport(const RenderViewport &viewport) override {
        viewport_ = viewport;
    }
    void begin_frame() override {
        draws_.clear();
    }
    void clear_framebuffer() override {}

    void draw_solid_rect(const SolidRectDraw &rect) override {
        if (rect.width <= 0 || rect.height <= 0)
            return;
        Draw draw;
        draw.vertices = rectangle(rect.x, rect.y, rect.width, rect.height);
        draw.red = rect.red;
        draw.green = rect.green;
        draw.blue = rect.blue;
        draw.semi = rect.semi_transparent;
        draw.opacity = rect.opacity;
        draws_.push_back(draw);
    }

    void draw_sprite(const SpriteDraw &sprite) override {
        if (sprite.width <= 0 || sprite.height <= 0)
            return;
        Draw draw;
        draw.vertices = rectangle(sprite.x, sprite.y, sprite.width, sprite.height, sprite.u, sprite.v,
                                  sprite.u + sprite.width, sprite.v + sprite.height);
        draw.tpage = sprite.tpage;
        draw.clut = sprite.clut;
        draw.red = sprite.red;
        draw.green = sprite.green;
        draw.blue = sprite.blue;
        draw.textured = sprite.textured;
        draw.semi = sprite.semi_transparent;
        draw.step_dx = sprite.step_dx;
        draw.step_dy = sprite.step_dy;
        draws_.push_back(draw);
    }

    void draw_textured_quad(const TexturedQuadDraw &quad) override {
        Draw draw;
        for (unsigned i = 0; i < 4; ++i)
            draw.vertices[i] = {static_cast<float>(quad.x[i]), static_cast<float>(quad.y[i]),
                                static_cast<float>(quad.u[i]), static_cast<float>(quad.v[i])};
        draw.tpage = quad.tpage;
        draw.clut = quad.clut;
        draw.red = quad.red;
        draw.green = quad.green;
        draw.blue = quad.blue;
        draw.textured = draw.quad = true;
        draw.continuous_uv = quad.continuous_uv;
        draw.semi = quad.semi_transparent;
        draw.step_dx = quad.step_dx;
        draw.step_dy = quad.step_dy;
        draw.opacity = quad.opacity;
        draws_.push_back(draw);
    }

    void submit_packet_chain(int link) override {
        packets(link, false);
    }
    void submit_packet_chain_full_step(int link) override {
        packets(link, true);
    }

    int present() override {
        const auto deadline = full_step_deadline_;
        full_step_deadline_.reset();
        half_step_deadline_.reset();
        const int presented = render(false, deadline);
        if (!presented && deadline) {
            PerfWaitScope wait_scope;
            gex_wait_until(*deadline);
        }
        return presented;
    }
    bool set_full_step_deadline(std::uint32_t deadline) override {
        if (!initialized_)
            return false;
        full_step_deadline_ = deadline;
        return true;
    }
    bool set_half_step_deadline(std::uint32_t deadline) override {
        if (!initialized_)
            return false;
        half_step_deadline_ = deadline;
        return true;
    }
    int present_half_step() override {
        const auto deadline = half_step_deadline_;
        half_step_deadline_.reset();
        full_step_deadline_.reset();
        if (viewport_.freeze_frame || draws_.empty())
            return 0;
        return render(true, deadline);
    }

    bool present_frame(FrameView frame) override {
        if (!ready() || !frame.pixels || frame.width <= 0 || frame.width > vram_pitch || frame.pitch < frame.width)
            return false;
        cpu_pixels_.resize(static_cast<std::size_t>(frame.width) * VideoWindow::height);
        for (int y = 0; y < VideoWindow::height; ++y)
            for (int x = 0; x < frame.width; ++x)
                cpu_pixels_[y * frame.width + x] =
                    frame_rgb(frame.pixels[static_cast<std::size_t>(y) * frame.pitch + x]);
        return present_rgb({cpu_pixels_.data(), frame.width * 4, frame.width, VideoWindow::height, true});
    }

    bool present_rgb(RgbFrameView frame) override {
        half_step_deadline_.reset();
        full_step_deadline_.reset();
        if (!ready() || !frame.pixels || frame.width <= 0 || frame.width > std::numeric_limits<int>::max() / 4 ||
            frame.height <= 0 || frame.pitch_bytes < frame.width * 4)
            return false;
        if (!image_.ensure(frame.width, frame.height))
            return false;
        if (!ensure_upload(frame.width, frame.height))
            return false;
        owned_rgb_.resize(static_cast<std::size_t>(frame.width) * frame.height);
        owned_rgb_width_ = frame.width;
        owned_rgb_height_ = frame.height;
        owned_rgb_filters_ = frame.apply_upscale;
        const auto *memory = bgfx::alloc(frame.width * frame.height * 4);
        for (int y = 0; y < frame.height; ++y)
            for (int x = 0; x < frame.width; ++x) {
                std::uint32_t pixel;
                std::memcpy(&pixel,
                            reinterpret_cast<const std::uint8_t *>(frame.pixels) +
                                static_cast<std::size_t>(y) * frame.pitch_bytes + x * 4,
                            4);
                owned_rgb_[y * frame.width + x] = pixel;
                auto *output = memory->data + (y * frame.width + x) * 4;
                output[0] = pixel >> 16;
                output[1] = pixel >> 8;
                output[2] = pixel;
                output[3] = 255;
            }
        // Render targets cannot be updated directly on every backend; stage a mutable upload texture.
        bgfx::updateTexture2D(upload_texture_, 0, 0, 0, 0, frame.width, frame.height, memory);
        next_view_ = 0;
        if (!copy(image_, upload_texture_, false))
            return false;
        logical_width_ = frame.width;
        logical_height_ = frame.height;
        if (!finish(image_, frame.apply_upscale))
            return false;
        last_was_rgb_ = true;
        return repaint();
    }

    void suspend() override {
        suspended_ = true;
        restored_ = true;
        shutdown();
    }

    bool resume() override {
        suspended_ = false;
        return ready();
    }

    bool repaint() override {
        half_step_deadline_.reset();
        full_step_deadline_.reset();
        return repaint_at({});
    }

    bool repaint_at(std::optional<std::uint32_t> deadline) {
        if (!ready() || !final_ || !bgfx::isValid(final_->texture))
            return false;
        if (filters_dirty_ && source_ && !finish(*source_, source_filters_))
            return false;
        int w, h;
        SDL_GetWindowSize(window_, &w, &h);
        if (w != out_width_ || h != out_height_)
            resize(w, h);
        perf_overlay_on_frame();
        const auto view = next_view_++;
        bgfx::resetView(view);
        bgfx::setViewRect(view, 0, 0, out_width_, out_height_);
        bgfx::setViewClear(view, BGFX_CLEAR_COLOR, 0x000000ff);
        bgfx::setViewMode(view, bgfx::ViewMode::Sequential);
        if (!paint_presentation(view, out_width_, out_height_))
            return false;
        if (deadline) {
#ifdef __ANDROID__
            // Prepare the complete backbuffer without presenting it before its deadline.
            bgfx::frame(BGFX_FRAME_FLUSH);
            next_view_ = 0;
#endif
            PerfWaitScope wait_scope;
            gex_wait_until(*deadline);
        }
        bgfx::frame();
        next_view_ = 0;
#ifdef __EMSCRIPTEN__
        emscripten_sleep(0);
#endif
        return true;
    }

    bool paint_presentation(bgfx::ViewId view, int width, int height) {
        const auto fit = compute_image_fit_rect(logical_width_, logical_height_, width, height, fit_);
        set_frame(width, height);
        const auto pre = compute_sharp_bilinear_scale(final_->width, final_->height, fit.w, fit.h);
        const float effect[]{static_cast<float>(scaling_), static_cast<float>(pre.sx), static_cast<float>(pre.sy), 0};
        const float material[8]{static_cast<float>(final_->width), static_cast<float>(final_->height)};
        bgfx::setUniform(effect_uniform_, effect);
        bgfx::setUniform(material_uniform_, material, 2);
        bgfx::setTexture(0, samplers_[0], final_->texture,
                         scaling_ == GEX_SCALING_BILINEAR ? linear_sampler : point_sampler);
        if (!submit(view, programs_[2], rectangle(fit.x, fit.y, fit.w, fit.h)))
            return false;
        if (!paint_performance_overlay(view, fit))
            return false;
        if (overlay_painter_)
            if (const auto overlay = overlay_painter_(width, height); overlay.pixels) {
                const int limit = static_cast<int>(bgfx::getCaps()->limits.maxTextureSize);
                if (width > limit || height > limit ||
                    static_cast<std::uint64_t>(width) * height > std::numeric_limits<int>::max() / 4)
                    return false;
                const bool recreate =
                    overlay_width_ != width || overlay_height_ != height || !bgfx::isValid(overlay_texture_);
                if (recreate) {
                    if (bgfx::isValid(overlay_texture_))
                        bgfx::destroy(overlay_texture_);
                    overlay_texture_ =
                        bgfx::createTexture2D(width, height, false, 1, bgfx::TextureFormat::RGBA8, point_sampler);
                    overlay_width_ = width;
                    overlay_height_ = height;
                }
                if (!bgfx::isValid(overlay_texture_))
                    return false;
                if (recreate || !overlay.revision || overlay.revision != overlay_revision_) {
                    const auto valid_region = [&](const OverlayFrame::Region &region) {
                        return region.x >= 0 && region.y >= 0 && region.width > 0 && region.height > 0 &&
                               region.x <= width - region.width && region.y <= height - region.height;
                    };
                    const auto upload = [&](const OverlayFrame::Region &region) {
                        const auto *memory = bgfx::alloc(region.width * region.height * 4);
                        auto *destination = memory->data;
                        for (int y = 0; y < region.height; ++y) {
                            const auto *source = overlay.pixels + (region.y + y) * width + region.x;
                            for (int x = 0; x < region.width; ++x) {
                                const auto pixel = source[x];
                                *destination++ = pixel >> 16;
                                *destination++ = pixel >> 8;
                                *destination++ = pixel;
                                *destination++ = pixel >> 24;
                            }
                        }
                        bgfx::updateTexture2D(overlay_texture_, 0, 0, region.x, region.y, region.width, region.height,
                                              memory);
                    };
                    const bool partial = !recreate && overlay.revision && overlay.previous_revision &&
                                         overlay.previous_revision == overlay_revision_ && !overlay.dirty.empty() &&
                                         std::all_of(overlay.dirty.begin(), overlay.dirty.end(), valid_region);
                    if (partial) {
                        for (const auto &region : overlay.dirty)
                            upload(region);
                    } else {
                        upload({0, 0, width, height});
                    }
                    overlay_revision_ = overlay.revision;
                }
                const float effect[]{0, 1, 1, 1};
                bgfx::setUniform(effect_uniform_, effect);
                bgfx::setTexture(0, samplers_[0], overlay_texture_, point_sampler);
                const auto state =
                    color_write | BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_INV_SRC_ALPHA);
                if (!submit(view, programs_[2], rectangle(0, 0, width, height), state))
                    return false;
            }
        return true;
    }

    void set_overlay_painter(std::function<OverlayFrame(int, int)> painter) override {
        overlay_painter_ = std::move(painter);
        overlay_revision_ = 0;
    }

    void configure(int scaling, int upscale, int fit, int vsync, int deband) override {
        filters_dirty_ |= upscale_ != gex_normalize_upscale_filter(upscale) || deband_ != (deband != 0);
        scaling_ = scaling;
        upscale_ = gex_normalize_upscale_filter(upscale);
        fit_ = fit;
        deband_ = deband != 0;
        if (vsync_ != (vsync != 0)) {
            vsync_ = vsync != 0;
            if (initialized_)
                resize(out_width_, out_height_);
        }
    }

    void resize(int width, int height) override {
        out_width_ = std::clamp(width, 1, 65535);
        out_height_ = std::clamp(height, 1, 65535);
        if (initialized_) {
            swap_chain_.width = out_width_;
            swap_chain_.height = out_height_;
            bgfx::reset(reset_flags(), &swap_chain_);
        }
    }

    void draw_rgb32_backdrop(const std::uint32_t *pixels, int width, int height, bool upload) override {
        if (!pixels || width != 320 || height != 240)
            return;
        if (upload || backdrop_pixels_.empty()) {
            backdrop_pixels_.assign(pixels, pixels + width * height);
            backdrop_dirty_ = true;
        }
        backdrop_active_ = true;
    }
    void clear_rgb32_backdrop() override {
        backdrop_active_ = false;
    }

    void capture_pause_backdrop() override {
        if (!ready() || !bgfx::isValid(scene_.texture) || !pause_.ensure(scene_.width, scene_.height))
            return;
        next_view_ = 0;
        if (!copy(pause_, scene_.texture)) {
            pause_.destroy();
            return;
        }
        bgfx::frame();
        next_view_ = 0;
        pause_draws_ = last_draws_;
        pause_vram_ = last_vram_;
        pause_viewport_ = last_viewport_;
        pause_backdrop_active_ = last_backdrop_active_;
        pause_backdrop_pixels_ = last_backdrop_pixels_;
    }
    void restore_pause_backdrop(unsigned brightness, unsigned alpha, unsigned overlay_brightness) override {
        pause_brightness_ = std::min(brightness, 256u);
        pause_alpha_ = std::min(alpha, 256u);
        pause_overlay_brightness_ = std::min(overlay_brightness, 256u);
    }
    void release_pause_backdrop() override {
        pause_.destroy();
        pause_alpha_ = pause_brightness_ = 0;
        pause_draws_.clear();
        pause_vram_.clear();
        pause_backdrop_pixels_.clear();
    }

    void draw_rgb555_card(const std::uint16_t *pixels, int width, int height, int x, int y) override {
        if (!pixels || width <= 0 || height <= 0)
            return;
        std::vector<std::uint32_t> card(320 * 240, 0);
        for (int row = 0; row < height; ++row)
            for (int col = 0; col < width; ++col)
                if (x + col >= 0 && x + col < 320 && y + row >= 0 && y + row < 240 &&
                    (pixels[row * width + col] & 0x8000)) {
                    // Cards use ARGB1555, not the framebuffer's PS1 BGR555 format.
                    const auto rgb = frame_rgb(pixels[row * width + col]);
                    card[(y + row) * 320 + x + col] = (rgb >> 16) | (rgb & 0x00ff00u) | ((rgb & 0xffu) << 16);
                }
        present_rgb({card.data(), 320 * 4, 320, 240, false});
    }

    bool read_pixels(std::vector<std::uint32_t> &pixels, int &width, int &height) override {
        if (!ready() || !final_)
            return false;
        width = final_->width;
        height = final_->height;
        return read_surface(*final_, pixels);
    }

    bool read_presented_pixels(std::vector<std::uint32_t> &pixels, int width, int height) override {
        if (!ready() || !final_ || !presentation_.ensure(width, height))
            return false;
        if (filters_dirty_ && source_ && !finish(*source_, source_filters_))
            return false;
        const auto id = view(presentation_);
        bgfx::setViewClear(id, BGFX_CLEAR_COLOR, 0x000000ff);
        if (!paint_presentation(id, width, height))
            return false;
        bgfx::frame();
        next_view_ = 0;
        return read_surface(presentation_, pixels);
    }

  private:
    void invalidate_vram() {
        vram_dirty_left_ = vram_dirty_top_ = 0;
        vram_dirty_right_ = vram_pitch;
        vram_dirty_bottom_ = vram_height;
    }

    void restore_vram(const std::vector<std::uint16_t> &pixels) {
        vram_ = pixels;
        invalidate_vram();
        recovery_vram_dirty_ = true;
    }

    bool read_surface(Surface &surface, std::vector<std::uint32_t> &pixels) {
        const int width = surface.width, height = surface.height;
        const auto readback = bgfx::createTexture2D(width, height, false, 1, bgfx::TextureFormat::RGBA8,
                                                    BGFX_TEXTURE_READ_BACK | BGFX_TEXTURE_BLIT_DST);
        if (!bgfx::isValid(readback))
            return false;
        std::vector<std::uint8_t> bytes(static_cast<std::size_t>(width) * height * 4);
        bgfx::blit(0, bgfx::TextureRegion(readback), bgfx::TextureRegion(surface.texture));
        const auto available = bgfx::read(bgfx::TextureRegion(readback), bytes.data());
        while (bgfx::frame() < available) {
        }
        bgfx::destroy(readback);
        pixels.resize(static_cast<std::size_t>(width) * height);
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < width; ++x) {
                const int row = origin_bottom_left_ ? height - 1 - y : y;
                const auto *p = bytes.data() + (row * width + x) * 4;
                pixels[y * width + x] = 0xff000000u | (p[0] << 16) | (p[1] << 8) | p[2];
            }
        next_view_ = 0;
        return true;
    }

    bool paint_performance_overlay(bgfx::ViewId id, const FitRect &fit) {
        const auto snapshot = perf_overlay_snapshot();
        if (!snapshot.enabled)
            return true;
        const auto len1 = std::strlen(snapshot.line1), len2 = std::strlen(snapshot.line2);
        const int box_width = static_cast<int>(std::max(len1, len2)) * kPerfOverlayCharStep + 6;
        const int box_x = (logical_width_ - box_width) / 2;
        const int box_y = logical_height_ == 240 ? 10 : 2;
        const double sx = static_cast<double>(fit.w) / logical_width_;
        const double sy = static_cast<double>(fit.h) / logical_height_;
        const auto geometry = [&](double x, double y, double w, double h) {
            return rectangle(fit.x + x * sx, fit.y + y * sy, w * sx, h * sy);
        };
        const auto state = color_write | BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_INV_SRC_ALPHA);
        const auto color = [&](std::uint32_t argb) {
            const float alpha = static_cast<float>(argb >> 24) / 255;
            const float rgba[]{static_cast<float>((argb >> 16) & 255) / 255 * alpha,
                               static_cast<float>((argb >> 8) & 255) / 255 * alpha,
                               static_cast<float>(argb & 255) / 255 * alpha, alpha};
            const float effect[]{0, 1, 1, 2};
            bgfx::setUniform(color_uniform_, rgba);
            bgfx::setUniform(effect_uniform_, effect);
            bgfx::setTexture(0, samplers_[0], dummy_texture_, point_sampler);
        };
        color(0x98000000u);
        if (!submit(id, programs_[2], geometry(box_x, box_y, box_width, len2 ? 21 : 11), state))
            return false;
        const bool changed = !performance_geometry_valid_ || performance_width_ != logical_width_ ||
                             performance_height_ != logical_height_ || performance_fit_.x != fit.x ||
                             performance_fit_.y != fit.y || performance_fit_.w != fit.w || performance_fit_.h != fit.h;
        const auto line = [&](PerformanceLine &cached, const char *text, std::size_t length, int y,
                              std::uint32_t argb) {
            if (changed || std::strcmp(cached.text.data(), text)) {
                cached.vertices.clear();
                unsigned part = 0;
                for (bool shadow : {true, false}) {
                    cached.first[part] = static_cast<unsigned>(cached.vertices.size());
                    int x = (logical_width_ - static_cast<int>(length) * kPerfOverlayCharStep) / 2;
                    for (std::size_t i = 0; i < length; ++i, x += kPerfOverlayCharStep) {
                        const auto *glyph = std::strchr(kPerfOverlayGlyphChars, text[i]);
                        if (!glyph)
                            continue;
                        for (int row = 0; row < kPerfOverlayGlyphHeight; ++row)
                            for (int col = 0; col < kPerfOverlayGlyphWidth; ++col)
                                if (kPerfOverlayGlyphs[glyph - kPerfOverlayGlyphChars][row] & (0x10u >> col)) {
                                    const auto quad =
                                        geometry(x + col + (shadow ? 2 : 1), y + row + (shadow ? 1 : 0), 1, 1);
                                    for (unsigned index : {0u, 1u, 2u, 2u, 1u, 3u})
                                        cached.vertices.push_back(quad[index]);
                                }
                    }
                    cached.count[part] = static_cast<unsigned>(cached.vertices.size()) - cached.first[part];
                    ++part;
                }
                if (!cached.vertices.empty()) {
                    if (!bgfx::isValid(cached.buffer))
                        cached.buffer = bgfx::createDynamicVertexBuffer(1, layout_, BGFX_BUFFER_ALLOW_RESIZE);
                    if (!bgfx::isValid(cached.buffer))
                        return false;
                    bgfx::update(cached.buffer, 0,
                                 bgfx::copy(cached.vertices.data(),
                                            static_cast<std::uint32_t>(cached.vertices.size() * sizeof(Vertex))));
                }
                std::strcpy(cached.text.data(), text);
            }
            for (unsigned part = 0; part < 2; ++part) {
                if (!cached.count[part])
                    continue;
                color(part == 0 ? 0xff000000u : argb);
                const float frame[]{static_cast<float>(frame_width_), static_cast<float>(frame_height_),
                                    origin_bottom_left_ ? 1.0f : 0.0f, 0};
                bgfx::setUniform(frame_uniform_, frame);
                bgfx::setVertexBuffer(0, cached.buffer, cached.first[part], cached.count[part]);
                bgfx::setState(state);
                bgfx::submit(id, programs_[2]);
            }
            return true;
        };
        if (!line(performance_lines_[0], snapshot.line1, len1, box_y + 2, snapshot.line1_argb) ||
            !line(performance_lines_[1], snapshot.line2, len2, box_y + 12, 0xffffffffu))
            return false;
        if (changed) {
            performance_fit_ = fit;
            performance_width_ = logical_width_;
            performance_height_ = logical_height_;
            performance_geometry_valid_ = true;
        }
        return true;
    }

    bool ready() {
        if (lost_ || suspended_)
            return false;
        if (restored_) {
            restored_ = false;
            const auto saved_draws = draws_;
            const auto saved_viewport = viewport_;
            const auto saved_last_draws = last_draws_;
            const auto saved_last_viewport = last_viewport_;
            const auto saved_vram = vram_, saved_last_vram = last_vram_;
            const auto saved_backdrop_pixels = backdrop_pixels_, saved_last_backdrop_pixels = last_backdrop_pixels_;
            const bool saved_backdrop = backdrop_active_, saved_last_backdrop = last_backdrop_active_;
            const bool saved_rgb = last_was_rgb_, saved_half = last_half_;
            const auto brightness = pause_brightness_, alpha = pause_alpha_;
            const bool recovered = [&] {
                shutdown();
                if (!open())
                    return false;
                if (!pause_vram_.empty()) {
                    pause_brightness_ = pause_alpha_ = 0;
                    restore_vram(pause_vram_);
                    draws_ = pause_draws_;
                    viewport_ = pause_viewport_;
                    viewport_.freeze_frame = false;
                    backdrop_active_ = pause_backdrop_active_;
                    backdrop_pixels_ = pause_backdrop_pixels_;
                    if (!render(false) || !pause_.ensure(scene_.width, scene_.height) || !copy(pause_, scene_.texture))
                        return false;
                    bgfx::frame();
                    next_view_ = 0;
                    pause_brightness_ = brightness;
                    pause_alpha_ = alpha;
                }
                restore_vram(saved_last_vram);
                backdrop_active_ = saved_last_backdrop;
                backdrop_pixels_ = saved_last_backdrop_pixels;
                backdrop_dirty_ = true;
                if (saved_rgb && !owned_rgb_.empty())
                    return present_rgb({owned_rgb_.data(), owned_rgb_width_ * 4, owned_rgb_width_, owned_rgb_height_,
                                        owned_rgb_filters_});
                if (!saved_last_vram.empty()) {
                    draws_ = saved_last_draws;
                    viewport_ = saved_last_viewport;
                    viewport_.freeze_frame = false;
                    return render(saved_half) != 0;
                }
                return true;
            }();
            draws_ = saved_draws;
            viewport_ = saved_viewport;
            last_draws_ = saved_last_draws;
            last_viewport_ = saved_last_viewport;
            restore_vram(saved_vram);
            last_vram_ = saved_last_vram;
            backdrop_pixels_ = saved_backdrop_pixels;
            last_backdrop_pixels_ = saved_last_backdrop_pixels;
            backdrop_active_ = saved_backdrop;
            last_backdrop_active_ = saved_last_backdrop;
            backdrop_dirty_ = true;
            last_was_rgb_ = saved_rgb;
            last_half_ = saved_half;
            pause_brightness_ = brightness;
            pause_alpha_ = alpha;
            if (!recovered) {
                shutdown();
                restored_ = true;
                return false;
            }
        }
        return initialized_;
    }

    void shutdown() {
        half_step_deadline_.reset();
        full_step_deadline_.reset();
        if (!initialized_)
            return;
        for (auto &line : performance_lines_) {
            if (bgfx::isValid(line.buffer))
                bgfx::destroy(line.buffer);
            line.buffer = BGFX_INVALID_HANDLE;
        }
        performance_geometry_valid_ = false;
        for (auto *surface : {&scene_, &snapshot_, &image_, &resolved_, &horizontal_, &vertical_, &scaled_, &mask_,
                              &pause_, &presentation_})
            surface->destroy();
        for (const auto texture : {vram_texture_, upload_texture_, backdrop_texture_, overlay_texture_, dummy_texture_})
            if (bgfx::isValid(texture))
                bgfx::destroy(texture);
        for (const auto handle : programs_)
            if (bgfx::isValid(handle))
                bgfx::destroy(handle);
        for (const auto handle : samplers_)
            if (bgfx::isValid(handle))
                bgfx::destroy(handle);
        for (const auto handle :
             {frame_uniform_, effect_uniform_, color_uniform_, material_uniform_, backdrop_uniform_})
            if (bgfx::isValid(handle))
                bgfx::destroy(handle);
        bgfx::shutdown();
        initialized_ = false;
        final_ = source_ = nullptr;
        next_view_ = 0;
        programs_.fill(BGFX_INVALID_HANDLE);
        samplers_.fill(BGFX_INVALID_HANDLE);
        frame_uniform_ = effect_uniform_ = color_uniform_ = material_uniform_ = backdrop_uniform_ = BGFX_INVALID_HANDLE;
        upload_texture_ = backdrop_texture_ = vram_texture_ = BGFX_INVALID_HANDLE;
        overlay_texture_ = BGFX_INVALID_HANDLE;
        dummy_texture_ = BGFX_INVALID_HANDLE;
        overlay_width_ = overlay_height_ = 0;
        upload_width_ = upload_height_ = 0;
        backdrop_dirty_ = true;
    }

    void set_frame(int w, int h) {
        frame_width_ = w;
        frame_height_ = h;
    }

    std::uint32_t reset_flags() const {
        const auto flags = vsync_ ? BGFX_RESET_VSYNC : BGFX_RESET_NONE;
#ifdef __ANDROID__
        return flags | BGFX_RESET_FLIP_AFTER_RENDER;
#else
        return flags;
#endif
    }

    bgfx::ViewId view(Surface &target, bool clear = false) {
        if (next_view_ >= bgfx::getCaps()->limits.maxViews - 8) {
            // Flush offscreen work before reusing view IDs; no draw may be silently dropped.
            bgfx::frame();
            next_view_ = 0;
        }
        const auto id = next_view_++;
        bgfx::resetView(id);
        bgfx::setViewFrameBuffer(id, target.framebuffer);
        bgfx::setViewRect(id, 0, 0, target.width, target.height);
        bgfx::setViewClear(id, clear ? BGFX_CLEAR_COLOR : BGFX_CLEAR_NONE, 0);
        bgfx::setViewMode(id, bgfx::ViewMode::Sequential);
        set_frame(target.width, target.height);
        return id;
    }

    template <typename T>
    bool submit(bgfx::ViewId view, bgfx::ProgramHandle program, const std::array<T, 4> &vertices,
                std::uint64_t state = color_write) {
        const std::array<T, 6> triangles{vertices[0], vertices[1], vertices[2], vertices[2], vertices[1], vertices[3]};
        return submit_triangles(view, program, triangles.data(), static_cast<unsigned>(triangles.size()), state);
    }

    template <typename T>
    bool submit_triangles(bgfx::ViewId view, bgfx::ProgramHandle program, const T *vertices, unsigned count,
                          std::uint64_t state = color_write) {
        if (!count) {
            bgfx::discard();
            return true;
        }
        const auto &layout = std::is_same_v<T, DrawVertex> ? draw_layout_ : layout_;
        bgfx::TransientVertexBuffer buffer;
        if (bgfx::getAvailTransientVertexBuffer(count, layout) < count)
            return false;
        bgfx::allocTransientVertexBuffer(&buffer, count, layout);
        std::memcpy(buffer.data, vertices, count * sizeof(T));
        const float frame[]{static_cast<float>(frame_width_), static_cast<float>(frame_height_),
                            origin_bottom_left_ ? 1.0f : 0.0f, 0};
        bgfx::setUniform(frame_uniform_, frame);
        bgfx::setVertexBuffer(0, &buffer);
        bgfx::setState(state);
        bgfx::submit(view, program);
        return true;
    }

    bool submit_quad(bgfx::ViewId id, const std::array<Vertex, 4> &vertices, int left, int right, int height,
                     const Draw &draw) {
        if (draw.continuous_uv)
            return submit(id, programs_[0], draw_vertices(vertices, draw));
        const auto &a = vertices[0];
        const auto &b = vertices[1];
        const auto &c = vertices[2];
        const auto &d = vertices[3];
        if (a.x == c.x && b.x == d.x && a.y == b.y && c.y == d.y && a.x != d.x && a.y != d.y) {
            auto adjusted = vertices;
            const float u_offset = a.x > b.x ? 1.0f - (b.u - a.u) / (a.x - b.x) : 0.0f;
            const float v_offset = a.y > c.y ? 1.0f - (c.v - a.v) / (a.y - c.y) : 0.0f;
            for (auto &vertex : adjusted) {
                vertex.u += u_offset;
                vertex.v += v_offset;
            }
            return submit(id, programs_[0], draw_vertices(adjusted, draw));
        }

        // The recovered quad rasterizer uses inclusive, fixed-point scanline spans, not triangle coverage.
        struct EdgePoint {
            std::int64_t x, u, v;
        };
        constexpr unsigned forward[]{1, 3, 0, 2};
        constexpr unsigned reverse[]{2, 0, 3, 1};
        unsigned top = 0;
        for (unsigned i = 1; i < 4; ++i)
            if (vertices[i].y < vertices[top].y)
                top = i;
        const auto edge_at = [&](int y, const unsigned *next, EdgePoint &point) {
            unsigned index = top;
            for (unsigned edge = 0; edge < 3; ++edge) {
                const auto &start = vertices[index];
                const auto &end = vertices[next[index]];
                const int dy = static_cast<int>(end.y - start.y);
                if (dy > 0 && y >= start.y && y < end.y) {
                    const auto interpolate = [&](float from, float to) {
                        return static_cast<std::int64_t>(from) * 65536 +
                               (static_cast<std::int64_t>(to - from) * 65536 / dy) * (y - static_cast<int>(start.y));
                    };
                    point = {interpolate(start.x, end.x), interpolate(start.u, end.u), interpolate(start.v, end.v)};
                    return true;
                }
                index = next[index];
            }
            return false;
        };
        const auto floor_fixed = [](std::int64_t value) {
            return static_cast<int>(value >= 0 ? value / 65536 : -((-value + 65535) / 65536));
        };
        const int first_y = std::max(0, static_cast<int>(vertices[top].y));
        const int last_y = std::min(height, static_cast<int>(std::max({a.y, b.y, c.y, d.y})));
        if (last_y <= first_y) {
            bgfx::discard();
            return true;
        }
        std::vector<DrawVertex> triangles;
        triangles.reserve(static_cast<std::size_t>(last_y - first_y) * 6);
        auto vertex = draw_vertices(vertices, draw)[0];
        for (int y = first_y; y < last_y; ++y) {
            EdgePoint start{}, end{};
            if (!edge_at(y, forward, start) || !edge_at(y, reverse, end))
                continue;
            if (start.x > end.x)
                std::swap(start, end);
            const int x = floor_fixed(start.x);
            const int end_x = floor_fixed(end.x);
            const int count = floor_fixed(end.x - start.x);
            if (!count || end_x <= left || x >= right)
                continue;
            const auto du = (end.u - start.u) / count;
            const auto dv = (end.v - start.v) / count;
            const int first = std::max(x, left);
            const int last = x + count + 1 - std::max(0, end_x - (right - 1));
            if (last <= first)
                continue;
            const auto u = start.u + du * (first - x);
            const auto v = start.v + dv * (first - x);
            auto row =
                rectangle(first, y, last - first, 1, static_cast<double>(u) / 65536, static_cast<double>(v) / 65536,
                          static_cast<double>(u + du * (last - first)) / 65536, static_cast<double>(v) / 65536);
            row[1].v = row[3].v = static_cast<float>(static_cast<double>(v + dv * (last - first)) / 65536);
            for (unsigned index : {0u, 1u, 2u, 2u, 1u, 3u}) {
                vertex.position = row[index];
                triangles.push_back(vertex);
            }
        }
        return submit_triangles(id, programs_[0], triangles.data(), static_cast<unsigned>(triangles.size()));
    }

    bool copy(Surface &target, bgfx::TextureHandle source, bool framebuffer = true, unsigned brightness = 256,
              unsigned alpha = 0, bool backdrop = false) {
        const auto id = view(target, true);
        const float effect[]{static_cast<float>(brightness), static_cast<float>(alpha), framebuffer ? 1.0f : 0.0f,
                             static_cast<float>(pause_overlay_brightness_)};
        const float fade[]{static_cast<float>(std::min(256u, static_cast<unsigned>(gPaletteFadeInitialBlue) * 2)),
                           static_cast<float>(std::min(256u, static_cast<unsigned>(gPaletteFadeInitialGreen) * 2)),
                           static_cast<float>(std::min(256u, static_cast<unsigned>(gPaletteFadeInitialRed) * 2)),
                           backdrop ? 1.0f : 0.0f};
        const bool pause_source = bgfx::isValid(pause_.texture) && source.idx == pause_.texture.idx;
        const float material[]{static_cast<float>(pause_source ? pause_.width : target.width),
                               static_cast<float>(pause_source ? pause_.height : target.height),
                               pause_source ? static_cast<float>((pause_.width - target.width) / 2) : 0.0f,
                               pause_source ? 1.0f : 0.0f,
                               static_cast<float>(pause_.width),
                               static_cast<float>(pause_.height),
                               static_cast<float>((pause_.width - target.width) / 2),
                               0};
        bgfx::setUniform(effect_uniform_, effect);
        bgfx::setUniform(material_uniform_, material, 2);
        bgfx::setUniform(backdrop_uniform_, fade);
        bgfx::setTexture(0, samplers_[0], source, point_sampler);
        // WebGL validates every sampler, even on untaken branches; stale bindings can alias the target.
        bgfx::setTexture(1, samplers_[1], alpha ? pause_.texture : dummy_texture_, point_sampler);
        bgfx::setTexture(3, samplers_[3], backdrop ? backdrop_texture_ : dummy_texture_, point_sampler);
        return submit(id, programs_[1], rectangle(0, 0, target.width, target.height));
    }

    bool ensure_upload(int w, int h) {
        if (w == upload_width_ && h == upload_height_ && bgfx::isValid(upload_texture_))
            return true;
        if (bgfx::isValid(upload_texture_))
            bgfx::destroy(upload_texture_);
        upload_texture_ = bgfx::createTexture2D(w, h, false, 1, bgfx::TextureFormat::RGBA8, point_sampler);
        upload_width_ = w;
        upload_height_ = h;
        return bgfx::isValid(upload_texture_);
    }

    bool filter(Surface &target, Surface &source, int kind, Surface *original = nullptr) {
        const auto id = view(target);
        const float effect[]{static_cast<float>(kind), static_cast<float>(source.width),
                             static_cast<float>(source.height), 0};
        bgfx::setUniform(effect_uniform_, effect);
        bgfx::setTexture(0, samplers_[0], source.texture, point_sampler);
        bgfx::setTexture(1, samplers_[1], original ? original->texture : dummy_texture_, point_sampler);
        bgfx::setTexture(4, samplers_[4], kind == 4 ? mask_.texture : dummy_texture_, point_sampler);
        return submit(id, kind == 5 ? programs_[4] : programs_[3], rectangle(0, 0, target.width, target.height));
    }

    bool finish(Surface &source, bool filters) {
        source_ = &source;
        source_filters_ = filters;
        Surface *processed = &source;
        if (filters && deband_) {
            if (!horizontal_.ensure(source.width, source.height) || !vertical_.ensure(source.width, source.height) ||
                !filter(horizontal_, source, 1) || !filter(vertical_, horizontal_, 2))
                return false;
            processed = &vertical_;
        }
        if (filters && upscale_ != GEX_UPSCALE_NONE) {
            if (!scaled_.ensure(source.width * 2, source.height * 2))
                return false;
            if (upscale_ == GEX_UPSCALE_XBRZ &&
                (!mask_.ensure(source.width, source.height) || !filter(mask_, *processed, 5)))
                return false;
            if (!filter(scaled_, *processed, upscale_ == GEX_UPSCALE_XBRZ ? 4 : 3, &source))
                return false;
            processed = &scaled_;
        }
        final_ = processed;
        filters_dirty_ = false;
        return true;
    }

    int render(bool half_step, std::optional<std::uint32_t> deadline = {}) {
        if (!ready())
            return 0;
        if (viewport_.freeze_frame)
            return repaint_at(deadline);
        const int w = std::clamp(viewport_.framebuffer_width, 1, vram_pitch);
        const int h = backdrop_active_ ? 240 : std::clamp(viewport_.framebuffer_height, 1, 240);
        if (!scene_.ensure(w, h) || !snapshot_.ensure(w, h) || !resolved_.ensure(w, h))
            return 0;
        next_view_ = 0;
        if (vram_dirty_right_ > vram_dirty_left_ && vram_dirty_bottom_ > vram_dirty_top_) {
            const int width = vram_dirty_right_ - vram_dirty_left_;
            const int height = vram_dirty_bottom_ - vram_dirty_top_;
            const auto *memory = bgfx::alloc(width * height * 2);
#if SDL_BYTEORDER == SDL_LIL_ENDIAN
            for (int y = 0; y < height; ++y)
                std::memcpy(memory->data + y * width * 2,
                            vram_.data() + (vram_dirty_top_ + y) * vram_pitch + vram_dirty_left_, width * 2);
#else
            for (int y = 0; y < height; ++y)
                for (int x = 0; x < width; ++x) {
                    const auto value = vram_[(vram_dirty_top_ + y) * vram_pitch + vram_dirty_left_ + x];
                    const int offset = (y * width + x) * 2;
                    memory->data[offset] = static_cast<std::uint8_t>(value);
                    memory->data[offset + 1] = static_cast<std::uint8_t>(value >> 8);
                }
#endif
            bgfx::updateTexture2D(vram_texture_, 0, 0, vram_dirty_left_, vram_dirty_top_, width, height, memory);
            vram_dirty_left_ = vram_pitch;
            vram_dirty_top_ = vram_height;
            vram_dirty_right_ = vram_dirty_bottom_ = 0;
        }
        if (backdrop_active_ && backdrop_dirty_) {
            if (!bgfx::isValid(backdrop_texture_))
                backdrop_texture_ =
                    bgfx::createTexture2D(320, 240, false, 1, bgfx::TextureFormat::RGBA8, point_sampler);
            const auto *memory = bgfx::alloc(320 * 240 * 4);
            for (unsigned i = 0; i < backdrop_pixels_.size(); ++i) {
                memory->data[i * 4] = backdrop_pixels_[i] >> 16;
                memory->data[i * 4 + 1] = backdrop_pixels_[i] >> 8;
                memory->data[i * 4 + 2] = backdrop_pixels_[i];
                memory->data[i * 4 + 3] = 255;
            }
            bgfx::updateTexture2D(backdrop_texture_, 0, 0, 0, 0, 320, 240, memory);
            backdrop_dirty_ = false;
        }
        auto current_view = view(scene_, true);
        bgfx::touch(current_view);
        if (bgfx::isValid(pause_.texture) && pause_brightness_) {
            if (!copy(scene_, pause_.texture, true, pause_brightness_))
                return 0;
            current_view = view(scene_);
        }
        const int left = std::clamp(viewport_.clip_left, 0, w);
        const int right = std::clamp(viewport_.clip_right, left, w);
        const int clip_height = std::clamp(viewport_.framebuffer_height, 0, h);
        bool snapshot_valid = false;
        snapshot_writes_.clear();
        const auto track_write = [&](const std::array<Vertex, 4> &vertices) {
            if (!snapshot_valid)
                return;
            if (snapshot_writes_.size() == 256) {
                snapshot_valid = false;
                snapshot_writes_.clear();
            } else {
                snapshot_writes_.push_back(draw_bounds(vertices, left, right, clip_height));
            }
        };
        for (std::size_t index = 0; index < draws_.size(); ++index) {
            const auto &draw = draws_[index];
            if (right == left || !clip_height)
                continue;
            const auto vertices = positioned_vertices(draw, half_step);
            if (outside_clip(vertices, left, right, clip_height))
                continue;
            if (draw.opacity < 255 || draw.semi) {
                const auto bounds = draw_bounds(vertices, left, right, clip_height);
                if (!snapshot_valid ||
                    std::any_of(snapshot_writes_.begin(), snapshot_writes_.end(),
                                [&](const DrawBounds &written) { return bounds.overlaps(written); })) {
                    if (!copy(snapshot_, scene_.texture))
                        return 0;
                    current_view = view(scene_);
                    snapshot_valid = true;
                    snapshot_writes_.clear();
                }
            }
            set_frame(w, h);
            bgfx::setTexture(2, samplers_[2], vram_texture_, point_sampler);
            bgfx::setTexture(1, samplers_[1], draw.opacity < 255 || draw.semi ? snapshot_.texture : dummy_texture_,
                             point_sampler);
            bgfx::setScissor(left, 0, right - left, clip_height);
            if (batchable(draw)) {
                batch_vertices_.clear();
                const auto append = [&](const std::array<Vertex, 4> &quad) {
                    track_write(quad);
                    const auto vertices = draw_vertices(quad, draws_[index]);
                    for (unsigned vertex : {0u, 1u, 2u, 2u, 1u, 3u})
                        batch_vertices_.push_back(vertices[vertex]);
                };
                append(vertices);
                constexpr unsigned max_batch_vertices = 1024 * 6;
                while (index + 1 < draws_.size() && batch_vertices_.size() < max_batch_vertices &&
                       batchable(draws_[index + 1])) {
                    const auto next = positioned_vertices(draws_[++index], half_step);
                    if (!outside_clip(next, left, right, clip_height))
                        append(next);
                }
                if (!submit_triangles(current_view, programs_[0], batch_vertices_.data(),
                                      static_cast<unsigned>(batch_vertices_.size())))
                    return 0;
            } else {
                track_write(vertices);
                if (!(draw.quad ? submit_quad(current_view, vertices, left, right, clip_height, draw)
                                : submit(current_view, programs_[0], draw_vertices(vertices, draw))))
                    return 0;
            }
        }
        Surface *source = &scene_;
        const unsigned alpha = bgfx::isValid(pause_.texture) ? pause_alpha_ : 0;
        if (backdrop_active_ || alpha) {
            if (!copy(resolved_, scene_.texture, true, 256, alpha, backdrop_active_))
                return 0;
            source = &resolved_;
        }
        logical_width_ = w;
        logical_height_ = h;
        if (!finish(*source, true))
            return 0;
        last_draws_ = draws_;
        last_viewport_ = viewport_;
        // Upload completion does not publish recovery state: a later draw/filter can still fail.
        if (recovery_vram_dirty_) {
            last_vram_ = vram_;
            recovery_vram_dirty_ = false;
        }
        last_backdrop_active_ = backdrop_active_;
        last_backdrop_pixels_ = backdrop_pixels_;
        last_half_ = half_step;
        last_was_rgb_ = false;
        return repaint_at(deadline);
    }

    void packets(int link, bool full_step) {
        unsigned mode = 0;
        unsigned remaining = draw_packet_words;
        for (auto *packet = tile_packet_at(link); packet && remaining--; packet = tile_packet_at(*packet)) {
            const auto *bytes = reinterpret_cast<const std::uint8_t *>(packet);
            const unsigned opcode = bytes[7];
            unsigned words = 0;
            if ((opcode & ~2u) == kOpcodeTexturedQuad)
                words = 10;
            else if ((opcode & ~2u) == kOpcodeSprite)
                words = 5;
            else if (opcode == kOpcodeDrawMode)
                words = 3;
            else if ((opcode & ~2u) == kOpcodeSolidRect)
                words = 4;
            else if (opcode == kOpcodeAlphaRect)
                words = 5;
            if (!words || !tile_packet_at(tile_packet_link(packet), words))
                continue;
            if (full_step && packet >= draw_packets + words &&
                reinterpret_cast<const std::uint8_t *>(packet - words)[7] == opcode)
                bytes = reinterpret_cast<const std::uint8_t *>(packet - words);
            if (opcode == kOpcodeDrawMode) {
                DrawModeCommand command;
                std::memcpy(&command, bytes, sizeof(command));
                mode = command.mode;
            } else if ((opcode & ~2u) == kOpcodeSprite) {
                SpriteCommand command;
                std::memcpy(&command, bytes, sizeof(command));
                draw_sprite({command.x, command.y, command.width, command.height, command.u, command.v,
                             static_cast<std::uint16_t>(mode), command.clut, command.red, command.green, command.blue,
                             static_cast<std::uint8_t>((mode >> 5) & 3), (opcode & 2) != 0, true});
            } else if ((opcode & ~2u) == kOpcodeSolidRect || opcode == kOpcodeAlphaRect) {
                AlphaRectCommand command{};
                std::memcpy(&command, bytes, words * 4);
                const auto &rect = command.rect;
                draw_solid_rect({rect.x, rect.y, rect.width, rect.height, rect.red, rect.green, rect.blue,
                                 static_cast<std::uint8_t>((mode >> 5) & 3), (opcode & 2) != 0,
                                 static_cast<std::uint8_t>(opcode == kOpcodeAlphaRect ? command.opacity : 255)});
            } else {
                TexturedQuadCommand command;
                std::memcpy(&command, bytes, sizeof(command));
                const TexturedQuadDraw quad{{command.x0, command.x1, command.x2, command.x3},
                                            {command.y0, command.y1, command.y2, command.y3},
                                            {command.u0, command.u1, command.u2, command.u3},
                                            {command.v0, command.v1, command.v2, command.v3},
                                            command.tpage,
                                            command.clut,
                                            command.red,
                                            command.green,
                                            command.blue,
                                            static_cast<std::uint8_t>((command.tpage >> 5) & 3),
                                            (opcode & 2) != 0};
                draw_textured_quad(quad);
                draws_.back().opacity = command.opacity && command.opacity < 255 ? command.opacity : 255;
            }
        }
    }

#ifdef __EMSCRIPTEN__
    static EM_BOOL context_lost(int, const void *, void *user) {
        static_cast<Renderer *>(user)->lost_ = true;
        return true;
    }
    static EM_BOOL context_restored(int, const void *, void *user) {
        auto &self = *static_cast<Renderer *>(user);
        self.lost_ = false;
        self.restored_ = true;
        return true;
    }
#endif
    bool lost_{}, restored_{}, suspended_{};
    bool last_was_rgb_{}, last_half_{}, owned_rgb_filters_{}, pause_backdrop_active_{};
    bool last_backdrop_active_{};
    int owned_rgb_width_{}, owned_rgb_height_{};
    std::vector<std::uint32_t> owned_rgb_;
    std::vector<std::uint16_t> pause_vram_, last_vram_;
    std::vector<std::uint32_t> pause_backdrop_pixels_, last_backdrop_pixels_;
    std::vector<Draw> last_draws_, pause_draws_;
    RenderViewport last_viewport_, pause_viewport_;
    SDL_Window *window_;
    GraphicsApi api_;
#ifdef __APPLE__
    SDL_MetalView metal_view_{};
#endif
    bool initialized_{}, origin_bottom_left_{}, backdrop_dirty_{true}, backdrop_active_{};
    bool recovery_vram_dirty_{true};
    int vram_dirty_left_{}, vram_dirty_top_{}, vram_dirty_right_{vram_pitch}, vram_dirty_bottom_{vram_height};
    bool vsync_{true}, deband_{};
    bool filters_dirty_{}, source_filters_{};
    std::optional<std::uint32_t> half_step_deadline_;
    std::optional<std::uint32_t> full_step_deadline_;
    std::function<OverlayFrame(int, int)> overlay_painter_;
    std::uint64_t overlay_revision_{};
    int overlay_width_{}, overlay_height_{};
    bgfx::SwapChain swap_chain_;
    int scaling_{GEX_SCALING_NEAREST}, upscale_{GEX_UPSCALE_NONE}, fit_{GEX_IMAGE_FIT_FIT};
    int out_width_{}, out_height_{}, logical_width_{320}, logical_height_{224}, upload_width_{}, upload_height_{};
    int frame_width_{1}, frame_height_{1};
    unsigned pause_brightness_{}, pause_alpha_{}, pause_overlay_brightness_{256};
    bgfx::ViewId next_view_{};
    RenderViewport viewport_{};
    bgfx::VertexLayout layout_, draw_layout_;
    std::vector<std::uint16_t> vram_;
    std::vector<Draw> draws_;
    std::vector<DrawVertex> batch_vertices_;
    std::vector<DrawBounds> snapshot_writes_;
    std::array<PerformanceLine, 2> performance_lines_;
    FitRect performance_fit_{};
    int performance_width_{}, performance_height_{};
    bool performance_geometry_valid_{};
    std::vector<std::uint32_t> cpu_pixels_, backdrop_pixels_;
    Surface scene_, snapshot_, image_, resolved_, horizontal_, vertical_, scaled_, mask_, pause_, presentation_;
    Surface *final_{};
    Surface *source_{};
    bgfx::TextureHandle vram_texture_ = BGFX_INVALID_HANDLE;
    bgfx::TextureHandle upload_texture_ = BGFX_INVALID_HANDLE;
    bgfx::TextureHandle backdrop_texture_ = BGFX_INVALID_HANDLE;
    bgfx::TextureHandle overlay_texture_ = BGFX_INVALID_HANDLE;
    bgfx::TextureHandle dummy_texture_ = BGFX_INVALID_HANDLE;
    std::array<bgfx::ProgramHandle, 5> programs_{
        {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE}};
    std::array<bgfx::UniformHandle, 5> samplers_{
        {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE}};
    bgfx::UniformHandle frame_uniform_ = BGFX_INVALID_HANDLE, effect_uniform_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle color_uniform_ = BGFX_INVALID_HANDLE, material_uniform_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle backdrop_uniform_ = BGFX_INVALID_HANDLE;
};

} // namespace

const std::vector<GraphicsApi> &BgfxRenderer::supported_apis() {
    static const auto apis = [] {
#if defined(__EMSCRIPTEN__)
        const GraphicsApi preferred[]{GraphicsApi::webgl2};
#elif defined(GEX_UWP)
        const GraphicsApi preferred[]{GraphicsApi::direct3d11};
#elif defined(_WIN32)
        const GraphicsApi preferred[]{GraphicsApi::direct3d11, GraphicsApi::direct3d12, GraphicsApi::vulkan,
                                      GraphicsApi::opengl};
#elif defined(__ANDROID__)
        const GraphicsApi preferred[]{GraphicsApi::vulkan, GraphicsApi::opengles};
#elif defined(__APPLE__)
        const GraphicsApi preferred[]{GraphicsApi::metal};
#else
        const GraphicsApi preferred[]{GraphicsApi::vulkan, GraphicsApi::opengl};
#endif
        bgfx::RendererType::Enum supported[bgfx::RendererType::Count];
        const auto count = bgfx::getSupportedRenderers(bgfx::RendererType::Count, supported);
        std::vector<GraphicsApi> result;
        for (auto api : preferred)
            if (shader_set(api) && std::find(supported, supported + count, renderer_type(api)) != supported + count)
                result.push_back(api);
        return result;
    }();
    return apis;
}

std::unique_ptr<BgfxRenderer> BgfxRenderer::create(SDL_Window *window, GraphicsApi api) {
    if (api == GraphicsApi::software)
        return nullptr;
    const auto &apis = supported_apis();
    if (api != GraphicsApi::automatic && std::find(apis.begin(), apis.end(), api) != apis.end()) {
        auto renderer = std::make_unique<Renderer>(window, api);
        if (renderer->open())
            return renderer;
    }
    for (auto candidate : apis) {
        if (candidate == api)
            continue;
        auto renderer = std::make_unique<Renderer>(window, candidate);
        if (renderer->open())
            return renderer;
    }
    return nullptr;
}

} // namespace gex
