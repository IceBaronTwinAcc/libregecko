#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/game/object.h"

extern "C" void object_draw_position_samples(GXObject *gob) {
    for (int i = 0; i < 64; ++i) {
        gob->gob_xpos = gObject287ParticleX[i];
        gob->gob_ypos = gObject287ParticleY[i];
        // Present each sample through the normal draw path with its own apparent motion.
        gob->gob_lastDrawX = gob->gob_xpos - gObject287ParticleVelocityX[i];
        gob->gob_lastDrawY = gob->gob_ypos - gObject287ParticleVelocityY[i];
        gob->gob_currentFrameGroup = 0;
        gob->gob_currentFrameIndex = gObject287ParticleFrame[i];
        GOB_DisplayObject(reinterpret_cast<GXObject *>(gob));
    }
    gob->gob_currentFrameGroup = 2;
    gob->gob_currentFrameIndex = 0;
}
