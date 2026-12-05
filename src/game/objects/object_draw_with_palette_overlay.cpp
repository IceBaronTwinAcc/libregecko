#include "gex/game/object.h"
#include "gex/game/object_api.h"

extern unsigned char gPaletteOverlayDebugMessage[];

extern "C" void object_draw_with_palette_overlay(GXObject *object) {
    GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(object));
    uint32_t originalPixelControl = object->gob_rect;
    object->gob_rect = 0x1f801f80;
    void *originalPalette = object->plut();
    object->set_plut(gPaletteOverlayDebugMessage);
    GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(object));
    object->gob_rect = originalPixelControl;
    object->set_plut(originalPalette);
}