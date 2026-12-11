#pragma once

struct GXObject;

namespace gex::menu {
enum class PauseResult { Resume, Title, Quit };
void cache_pause_font(GXObject &title_font);
void release_pause_font();
PauseResult run_pause_menu();
}

extern "C" int gex_pause_menu_active();
