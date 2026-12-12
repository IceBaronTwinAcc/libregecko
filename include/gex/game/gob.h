#pragma once

#include <cstdint>

#include "gex/game/globals.h"
#include "gex/game/object.h"
#include "gex/game/player_api.h"

extern "C" {
void GOB_ResetState(GXObject *gob);
void GOB_DisplayObject(GXObject *gob);
void GOB_PutObjectInfrontOfObject(GXObject *front, GXObject *back);
void GOB_RemoveObject(GXObject *gob);
GXObject *GOB_AddObject(int x, int y, int id, void *extra);
int OBI_CheckRemoveObject(GXObject *gob);
}

inline void gex_resolve_rider_render_position(const GXObject *object, int &renderX, int &renderY) {
    renderX = object->gob_xpos;
    renderY = object->gob_ypos;
    const GXObject *support = nullptr;
    if (object->rider() != nullptr && object->gob_f114 == 0) {
        support = object->rider();
    } else if (object == gPlayerObject && platform_support_object != nullptr) {
        support = static_cast<const GXObject *>(platform_support_object);
    }
    if (support == nullptr || support == object || (support->gob_flags & 0x100000u) != 0) {
        return;
    }
    int supportX = support->gob_xpos;
    int supportY = support->gob_ypos;
    for (const GXObject *parent = support->parent(); parent != nullptr; parent = parent->parent()) {
        supportX += parent->gob_xpos;
        supportY += parent->gob_ypos;
    }
    // Quantize the rider's render position relative to the support platform's integer pixel
    // origin so subpixel phase differences cannot cause +/-1 px vibration on moving platforms.
    const bool supportRoundsOrigin =
        (support->gob_angle == 0) && (support->gob_xScale != 0x10000 || support->gob_yScale != 0x10000);
    const uint32_t supportBias = supportRoundsOrigin ? 0x8000u : 0u;
    const uint32_t supportPixelX = (static_cast<uint32_t>(supportX) + supportBias) & ~0xffffu;
    const uint32_t supportPixelY = (static_cast<uint32_t>(supportY) + supportBias) & ~0xffffu;
    const uint32_t relPixelX = (static_cast<uint32_t>(renderX) - static_cast<uint32_t>(supportX) + 0x8000u) & ~0xffffu;
    const uint32_t relPixelY = (static_cast<uint32_t>(renderY) - static_cast<uint32_t>(supportY) + 0x8000u) & ~0xffffu;
    renderX = static_cast<int>(supportPixelX + relPixelX);
    renderY = static_cast<int>(supportPixelY + relPixelY);
}
