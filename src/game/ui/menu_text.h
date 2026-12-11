#pragma once

struct GXObject;

namespace gex::menu {
struct Keys {
    bool up, down, left, right, confirm, cancel;
};

struct TextWave {
    unsigned phase;
    int scale20;
};

void centered_text(GXObject *font, int center, int y, int scale, bool selected, const char *label);
void centered_text(GXObject *font, int center, int y, int scale, TextWave wave, const char *label);
void enter_pause_options();
bool update_pause_options(Keys keys);
void render_pause_options(GXObject *font);
} // namespace gex::menu
