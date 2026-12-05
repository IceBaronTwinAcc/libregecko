#include "gex/game/object.h"
extern "C" {
extern "C" int object_draw_animated_palette_and_particles(GXObject *obj, int param);

extern "C" void object_draw_particle_overlay_with_emission(GXObject *object) {
    object_draw_animated_palette_and_particles(object, 0);
}
}
