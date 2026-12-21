#pragma once

#include "gex/platform/input.h"

#include <SDL.h>

#include <cstdint>
#include <string>
#include <vector>

namespace gex::sdl {

enum class TouchControlType : int {
    DPad = 0,
    Stick = 1,
    Jump = 2,
    Whip = 3,
    Lash = 4,
    Run = 5,
    Pause = 6,
};

struct TouchControlItem {
    int id{};
    TouchControlType type{TouchControlType::Jump};
    float x{0.5f};
    float y{0.5f};
    float scale{1.0f};
};

class TouchOverlay {
  public:
    void init();
    void apply_settings(int dpad_style, int opacity, int scale, int haptics);
    void set_safe_area(int left, int top, int right, int bottom);
    void set_android_device_caps(bool has_touchscreen, bool has_hardware_keyboard);
    void refresh_device_state();
    void notify_non_touch_input();
    void release_all_inputs();

    void open_editor();
    void close_editor(bool save);
    bool editing() const {
        return edit_mode_;
    }
    bool visible() const;

    // Returns true if the event was consumed by the overlay.
    bool handle_event(const SDL_Event &event, int win_w, int win_h, int out_w, int out_h);
    void merge_input(bool sample_primary, InputFrame &frame);
    bool is_skip_pressed();
    void render(SDL_Renderer *renderer, int out_w, int out_h);
    void release_textures();

  private:
    struct FingerState {
        SDL_FingerID id{};
        float x{};
        float y{};
        int item_id{-1};
    };

    struct ToolbarRect {
        SDL_FRect rect{};
        int action{};
        const char *label{};
        bool enabled{true};
        bool primary{false};
    };

    void load_layout();
    void save_layout() const;
    void reset_layout_to_defaults();
    void swap_dpad_style(int dpad_style);
    int next_item_id() const;

    float safe_left(int out_w) const;
    float safe_top(int out_h) const;
    float safe_width(int out_w) const;
    float safe_height(int out_h) const;
    float item_center_x(const TouchControlItem &item, int out_w) const;
    float item_center_y(const TouchControlItem &item, int out_h) const;
    float item_radius(const TouchControlItem &item, int out_w, int out_h) const;
    int hit_test_item(float px, float py, int out_w, int out_h, bool prefer_action) const;

    void recompute_gameplay_state();
    void update_directional_from_point(const TouchControlItem &item, float px, float py, int out_w, int out_h);
    void trigger_haptic(bool press) const;

    // Editor helpers
    void build_toolbar(int out_w, int out_h, std::vector<ToolbarRect> &out) const;
    void build_add_picker(int out_w, int out_h, std::vector<ToolbarRect> &out) const;
    bool handle_editor_pointer_down(std::int64_t pointer_id, float px, float py, int out_w, int out_h);
    bool handle_editor_pointer_move(std::int64_t pointer_id, float px, float py, int out_w, int out_h);
    bool handle_editor_pointer_up(std::int64_t pointer_id, float px, float py, int out_w, int out_h);
    void execute_toolbar_action(int action_id);
    void spawn_control(TouchControlType type);
    TouchControlItem *find_item(int id);
    const TouchControlItem *find_item(int id) const;
    SDL_Texture *get_action_icon(SDL_Renderer *renderer, TouchControlType type);

    bool initialized_{false};
    bool settings_initialized_{false};
    int dpad_style_{0};
    int opacity_{70};
    int global_scale_{100};
    int haptics_{1};

    int safe_insets_[4]{0, 0, 0, 0}; // left, top, right, bottom
    bool has_touchscreen_{false};
    bool joystick_connected_{false};
    bool keyboard_connected_{false};
    bool android_caps_known_{false};
    bool android_has_touchscreen_{false};
    bool android_has_keyboard_{false};
    bool auto_visible_{false};
    bool non_touch_suppressed_{false};
    bool touch_active_{false};

    std::vector<TouchControlItem> items_;
    std::vector<TouchControlItem> saved_before_edit_;

    // Gameplay multi-touch state
    bool has_dir_finger_{false};
    SDL_FingerID dir_finger_id_{0};
    int dir_item_id_{-1};
    float stick_nx_{0.0f};
    float stick_ny_{0.0f};
    std::vector<FingerState> button_fingers_;

    std::uint32_t current_buttons_{0};
    std::uint32_t current_dirs_{0};
    std::uint32_t prev_buttons_{0};
    std::uint32_t prev_dirs_{0};
    std::uint32_t pause_count_{0};
    std::uint32_t seen_pause_count_{0};

    // Editor state
    bool edit_mode_{false};
    bool add_picker_open_{false};
    int selected_id_{-1};
    bool dragging_{false};
    std::int64_t drag_pointer_id_{0};
    float drag_offset_x_{0.0f};
    float drag_offset_y_{0.0f};
    bool pinching_{false};
    std::int64_t pinch_id_a_{0};
    std::int64_t pinch_id_b_{0};
    float pinch_ax_{0.0f}, pinch_ay_{0.0f};
    float pinch_bx_{0.0f}, pinch_by_{0.0f};
    float pinch_start_dist_{1.0f};
    float pinch_start_scale_{1.0f};

    SDL_Renderer *icon_renderer_{nullptr};
    SDL_Texture *action_icons_[4]{nullptr, nullptr, nullptr, nullptr};
};

TouchOverlay &touch_overlay();

} // namespace gex::sdl

extern "C" {
void gex_touch_apply_settings(int dpad_style, int opacity, int scale, int haptics);
void gex_touch_open_editor(void);
int gex_touch_is_skip_pressed(void);
}
