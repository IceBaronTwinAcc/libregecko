#pragma once

struct GXObject;

namespace gex::menu {
void centered_text(GXObject *font, int center, int y, int scale, bool selected, const char *label);
}
