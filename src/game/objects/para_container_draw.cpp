#include "gex/game/object.h"
#include "gex/game/globals.h"

#include "gex/engine/parallax.h"

extern "C" void ParaContainerDraw(const GXObject *object) {
    if (!gLevelM1EnterLevelStateFlagSlot3)
        return;
    const auto slot = static_cast<uint32_t>(object->gob_work2);
    if (!slot || slot > gex::parallax_capacity)
        return;
    const auto &archive = gex::parallax_archives[slot - 1];
    if (archive.sectors && static_cast<uint32_t>(archive.index) == static_cast<uint32_t>(object->gob_work0))
        PAR_DrawParallax(archive.sectors, archive.first, gLevelOb259Counter, gLevelM1PlayLevelStateFlagSlot2);
}
