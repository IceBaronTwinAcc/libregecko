#include "gex/engine/audio_api.h"
#include "gex/engine/debug.h"
#include "gex/game/object_api.h"
#include "gex/game/globals.h"
#include "gex/game/level_api.h"
#include "gex/game/offset.h"
#include "gex/game/object.h"
#include "gex/game/level_state.h"
#include "gex/game/level_blocks.h"

extern "C" {

GXObject *GOB_AddObject(int, int, int, void *);

extern Offset gPlayerBreakImpactOffsets[];
extern int gPlayerBreakableObjectTypes[];
extern int gPlayerBreakableObjectResponses[];
extern int gPlayerBreakAnimationState;
extern int gPlayerBreakImpactCooldown;
extern char gPlayerBreakBlockedDebugMessage[];
extern char gPlayerBreakUnsupportedDebugMessage[];
int PlayerTryBreakStuff(int tileX, int tileY) {
    int blockX;
    int i;
    int fragmentKind;
    int rows;
    int cols;
    GXObject *fragmentObject;
    const unsigned char *tileBlock;
    int contourHeight;
    int tileType;
    tileBlock = GOB_GetBlockAddress(gBlockAnims, tileX, tileY);
    if (gex::archive_half(tileBlock + 2) &&
        (contourHeight = M1_GetContourDataFromID(reinterpret_cast<const gex::LevelState *>(gBlockAnims),
                                                 gex::archive_half(tileBlock + 2), tileX)) != 0 &&
        (tileY & 0x1f0000) < contourHeight - (short)0x10000)
        return 0;
    tileType = gex::archive_half(tileBlock + 6);
    if (*(int *)(reinterpret_cast<const unsigned char *>(gTileAttributeTable) + tileType * 32) & 0x10000000) {
        tileType -= 0x40;
        if (0xb < tileType) {
            if ((tileY & 0x1f0000) < 0x100000)
                return 0;
            tileType -= 0x38;
        }
        tileX &= 0xffe00000;
        tileY &= 0xffe00000;
        tileX += gPlayerBreakImpactOffsets[tileType].dx;
        tileY += gPlayerBreakImpactOffsets[tileType].dy;
        fragmentKind = M1_GetBlockAttributeIDAtPos(gBlockAnims, tileX + 0x200000, tileY + 0x200000) - 0x48;
        if (fragmentKind < 0 || fragmentKind >= 4) {
            assert_fail(gPlayerBreakUnsupportedDebugMessage, tileX / 0x200000 + 1, tileY / 0x200000 + 1);
            return 1;
        }
        if (!gPlayerLevelResourcePointers[fragmentKind]) {
            assert_fail(gPlayerBreakBlockedDebugMessage, fragmentKind);
            return 1;
        }
        SND_PlaySoundNoPosition(0x83, 0x80);
        i = 0;
        for (rows = 3; rows; rows--) {
            blockX = tileX;
            for (cols = 3; cols; cols--) {
                SetTileToAlternate(blockX, tileY);
                fragmentObject = GOB_AddObject(0x5c, blockX + 0x100000, tileY + 0x100000,
                                               gPlayerLevelResourcePointers[fragmentKind]);
                if (fragmentObject) {
                    fragmentObject->gob_flags |= 0xc000;
                    fragmentObject->gob_maxxVel = 0x7fff0000;
                    fragmentObject->gob_xVel = gPlayerBreakableObjectTypes[i];
                    fragmentObject->gob_xAccl = 0;
                    fragmentObject->gob_maxyVel = 0x7fff0000;
                    fragmentObject->gob_yVel = gPlayerBreakableObjectResponses[i];
                    fragmentObject->gob_yAccl = gPlayerBreakAnimationState;
                    fragmentObject->gob_work0 = gPlayerBreakImpactCooldown;
                    fragmentObject->gob_state = 0x30;
                    GOB_SetObjectDisplayPriority(fragmentObject, 4);
                }
                i += 1;
                blockX += 0x200000;
            }
            tileY += 0x200000;
        }
        return 1;
    }
    return 0;
}
}
