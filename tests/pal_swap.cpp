#include "gex/engine/audio_api.h"
#include "gex/engine/glob_runtime.h"
#include "gex/engine/graphics_storage.h"
#include "gex/engine/image_cache.h"
#include "gex/engine/render_api.h"
#include "gex/engine/render_records.h"
#include "gex/engine/archive_file.h"
#include "gex/engine/sound_bank.h"
#include "gex/game/globals.h"
#include "gex/game/level_api.h"
#include "gex/game/object.h"
#include "gex/platform/input.h"
#include "gex/platform/renderer.h"
#include "gex/platform/video.h"

#include <algorithm>
#include <cstdio>
#include <string>

extern "C" {
void graphics_reset_draw_packet_pool();
void gfx_initialize_render_surfaces();
void gfx_open_graphics(int);
void graphics_clear_frame_unless_frozen();
void pause_capture_backdrop();
void SFX_Open();
void SND_Init();
void SND_DeInit();
void SND_Destroy();
int MUS_QueuePlay(int);
void MUS_PlayMusic();
void MUS_Stop();
int VFX_SetTableEntry(int, int, int);
void VFX_QueueToLoad(int);
void SetSoundEffectVolume(int, int);
void map_draw_remote_selection(GXObject *);
}

namespace {
struct Renderer final : gex::RendererBackend {
    std::string calls;
    gex::SolidRectDraw rect{};
    gex::TexturedQuadDraw quad{};
    unsigned quads = 0;
    bool uploaded = false;

    bool upload_vram(Rect16 region, const void *pixels, VramPixelEncoding encoding) override {
        calls += 'u';
        uploaded = region.x == 320 && region.y == 42 && region.w == 1 && region.h == 1 &&
                   *static_cast<const uint16_t *>(pixels) == 0x1234 && encoding == VramPixelEncoding::native;
        return uploaded;
    }
    void submit_packet_chain(int) override {
        calls += 'x';
    }
    int present() override {
        calls += 'p';
        return 1;
    }
    void clear_framebuffer() override {
        calls += 'c';
    }
    bool uses_direct_submission() const override {
        return true;
    }
    void begin_frame() override {
        calls += 'b';
    }
    void draw_solid_rect(const gex::SolidRectDraw &draw) override {
        calls += 'r';
        rect = draw;
    }
    void draw_textured_quad(const gex::TexturedQuadDraw &draw) override {
        quad = draw;
        ++quads;
    }
};

bool test_renderer() {
    Renderer renderer;
    gex::bind_renderer(&renderer);
    graphics_reset_draw_packet_pool();
    int packet_link = 0xffffff;
    auto *previous_tail = gGraphicsGraphicsQueueSpriteDrawPacketsTable;
    gGraphicsGraphicsQueueSpriteDrawPacketsTable = &packet_link;
    auto *cursor = gTileDrawPacketCursor;
    const uint16_t pixel = 0x1234;
    const bool uploaded = gex_renderer_upload_vram({320, 42, 1, 1}, &pixel, VramPixelEncoding::native);
    gex_renderer_begin_frame();
    tiles_queue_draw_mode_and_sprite(nullptr, 2 << 16, 3 << 16, 4 << 16, 5 << 16, 0x7c01, 0x80);
    gex_renderer_clear_framebuffer();
    GFX_Flush();
    gex::bind_renderer(nullptr);
    const bool bypassed = cursor == gTileDrawPacketCursor &&
                          gGraphicsGraphicsQueueSpriteDrawPacketsTable == &packet_link && packet_link == 0xffffff;
    gGraphicsGraphicsQueueSpriteDrawPacketsTable = previous_tail;
    const auto &rect = renderer.rect;
    return uploaded && renderer.calls == "ubrcpc" && rect.x == 2 && rect.y == 3 && rect.width == 4 &&
           rect.height == 5 && rect.red == 248 && rect.green == 0 && rect.blue == 8 && rect.semi_transparent &&
           bypassed && !gex::active_renderer();
}

bool test_direct_renderer_preserves_vram() {
    Renderer renderer;
    constexpr uint16_t pixel = 0x1234;
    gex::vram.fill(pixel);
    gTileRendererUnknownMode = 0;

    gex::bind_renderer(&renderer);
    gfx_initialize_render_surfaces();
    gfx_open_graphics(2);
    gGraphicsRedrawRequested = 0;
    graphics_clear_frame_unless_frozen();
    gGraphicsRedrawRequested = 1;
    graphics_clear_frame_unless_frozen();
    pause_capture_backdrop();
    gGraphicsRedrawRequested = 0;
    gex::bind_renderer(nullptr);

    return gTileRendererUnknownMode == -1 && renderer.calls == "c" &&
           std::all_of(gex::vram.begin(), gex::vram.end(), [=](uint16_t word) { return word == pixel; });
}

bool test_remote_beam() {
    Renderer renderer;
    unsigned char image[32]{};
    gex::write_archive_word(image, 4 << 16);
    gex::write_archive_word(image + 4, 4 << 16);
    image[16] = 0x42;
    gex::write_archive_half(image + 20, 1);
    image[22] = image[23] = 4;
    GlobExtra cel{};
    cel.image = image;
    GlobExtra *cels[]{&cel, nullptr};
    GXObFrame frame{};
    frame.extras = cels;
    GXObFrame *beam[]{&frame};
    GXObFrame *empty[]{nullptr};
    GXObFrame **groups[0x20];
    for (auto &group : groups)
        group = empty;
    groups[0x1f] = beam;
    Glob glob{};
    glob.gxlob_anims = groups;

    GXObject bar{}, target{};
    bar.set_load_data(&glob);
    bar.gob_work2 = 1; // Slot centered at x=160.
    bar.gob_work4 = bar.gob_work6 = bar.gob_work7 = 1;
    bar.gob_flashTime = -1;
    bar.set_work_ptr_slot(5, &target);
    target.gob_xpos = 240 << 16;
    target.gob_ypos = 100 << 16;
    ImageCacheEntry tile{};
    gGobTextureCacheEntries = &tile;
    gLevelRemoteDiscoveryFlags[1] = 1;
    gRenderCameraOffsetX = 39;
    gLevelM1PlayLevelStateFlag = 12 << 16;
    gLevelM1PlayLevelStateFlagSlot3 = 9 << 16;

    gex::bind_renderer(&renderer);
    map_draw_remote_selection(&bar);
    gex::bind_renderer(nullptr);
    gLevelRemoteDiscoveryFlags[1] = 0;
    gGobTextureCacheEntries = nullptr;
    gRenderCameraOffsetX = gLevelM1PlayLevelStateFlag = gLevelM1PlayLevelStateFlagSlot3 = 0;

    const auto &quad = renderer.quad;
    return renderer.quads == 1 && quad.x[0] + quad.x[1] == 2 * 187 && quad.y[0] + quad.y[1] == 2 * 45 &&
           quad.x[2] + quad.x[3] == 2 * 267 && quad.y[2] + quad.y[3] == 2 * 91;
}

struct Sound final : gex::SoundEngineBackend {
    std::string calls;
    int track = -1, voice = -1, volume = -1;

    bool open_sound_bank() override {
        calls += 'o';
        return true;
    }
    void init() override {
        calls += 'i';
    }
    void deinit() override {
        calls += 'd';
    }
    void destroy() override {
        calls += 'x';
    }
    void play_sfx(int, int, int, int) override {}
    void play_preview_sound(int, int) override {}
    void queue_voice(int id) override {
        calls += 'v';
        voice = id;
    }
    void reset_voice() override {}
    bool voice_busy() const override {
        return false;
    }
    void queue_music(int id) override {
        calls += 'q';
        track = id;
    }
    void play_music() override {
        calls += 'p';
    }
    void play_music_once() override {}
    void stop_music() override {
        calls += 's';
    }
    void pause_music(bool) override {}
    bool music_active() const override {
        return false;
    }
    void set_sfx_volume(int level) override {
        calls += 'l';
        volume = level;
    }
    void set_voice_volume(int) override {}
    void set_music_volume(int) override {}
};

bool test_sound() {
    Sound sound;
    gex::bind_sound_engine(&sound);
    SFX_Open();
    const bool native_bank = !gSFXTable;
    SND_Init();
    const bool native_device = !gAudioDevice;
    MUS_QueuePlay(12);
    MUS_PlayMusic();
    MUS_Stop();
    VFX_SetTableEntry(0, 49, 1);
    VFX_QueueToLoad(1);
    SetSoundEffectVolume(37, 0);
    SND_DeInit();
    SND_Destroy();
    gex::bind_sound_engine(nullptr);
    return native_bank && native_device && !gSFXTable && sound.calls == "oilqpsvldx" && sound.track == 12 &&
           sound.voice == 49 && sound.volume == 37 && !gex::active_sound_engine();
}

struct Input final : gex::InputBackend {
    unsigned polls = 0, joystick_id = 0;
    gex::InputFrame poll(bool sample_primary) override {
        ++polls;
        return {sample_primary ? gex::action(gex::Action::Jump) : 0, gex::action(gex::Action::Whip), 'g',
                gex::MenuDirection::Right, sample_primary};
    }
    bool read_joystick(unsigned id, GexJoystickState *state) override {
        joystick_id = id;
        *state = {123, 456, 7};
        return true;
    }
};

bool test_input() {
    gex::bind_video_window(nullptr);
    Input input;
    gex::bind_input_backend(&input);
    gex::InputFrame frame{};
    gex_read_actions(&frame, true);
    const bool primary = frame.primary == gex::action(gex::Action::Jump) && frame.focused;
    gex_read_actions(&frame, false);
    GexJoystickState state{};
    const bool joystick = gex_read_joystick(2, &state);
    gex::bind_input_backend(nullptr);
    return primary && !frame.primary && frame.secondary == gex::action(gex::Action::Whip) && frame.character == 'g' &&
           frame.direction == gex::MenuDirection::Right && !frame.focused && input.polls == 2 && joystick &&
           input.joystick_id == 2 && state.x == 123 && state.y == 456 && state.buttons == 7 &&
           !gex::active_input_backend();
}
} // namespace

int main() {
    const bool renderer = test_renderer(), beam = test_remote_beam(), sound = test_sound(), input = test_input();
    const bool vram = test_direct_renderer_preserves_vram();
    if (!renderer || !beam || !sound || !input || !vram)
        std::fprintf(stderr, "PAL swap failed: renderer=%d beam=%d sound=%d input=%d vram=%d\n", renderer, beam, sound,
                     input, vram);
    return renderer && beam && sound && input && vram ? 0 : 1;
}
