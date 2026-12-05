#include "gex/game/gob.h"
#include "gex/game/object.h"
#include <stdint.h>
#include "gex/game/tile_attributes.h"
#include "gex/engine/level_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
extern "C" {

void tiles_apply_directional_alternate_pattern(int, int, int, unsigned int, int);

extern int gObject284AnimationDelay;

void directional_tile_pattern_animation_do_it(GXObject *gob) {
    int direction = gob->gob_work3;
    unsigned int tileAttributeOrEnabled = (unsigned int)(gob->gob_work2 != 0);
    int xPos = gob->gob_xpos;
    int yPos = gob->gob_ypos;
    if (gob->gob_work1 == 0) {
        gob->gob_work1 = 1;
        tileAttributeOrEnabled = M1_GetBlockAttributeIDAtPos(gBlockAnims, (unsigned int)xPos, (unsigned int)yPos);
        int tileAttributeValue = static_cast<int>(gex_tile_attributes[tileAttributeOrEnabled].word1);
        gob->gob_work2 = tileAttributeValue;
        tileAttributeOrEnabled = (unsigned int)(tileAttributeValue != 0);
        tiles_apply_directional_alternate_pattern((int)xPos, (int)yPos, (int)direction, tileAttributeOrEnabled, 0);
    }
    int animationCounter = gob->gob_work0 + 1;
    gob->gob_work0 = animationCounter;
    if (animationCounter >= gObject284AnimationDelay) {
        gob->gob_work0 = 0;
        animationCounter = gob->gob_work1 + 1;
        gob->gob_work1 = animationCounter;
        if (animationCounter == 6) {
            tiles_apply_directional_alternate_pattern((int)xPos, (int)yPos, (int)direction, tileAttributeOrEnabled, 2);
            gTileAnimationObjects[gob->gob_work3] = nullptr;
            GOB_RemoveObject(gob);
            return;
        }
        tiles_apply_directional_alternate_pattern((int)xPos, (int)yPos, (int)direction, tileAttributeOrEnabled, 1);
    }
}
}