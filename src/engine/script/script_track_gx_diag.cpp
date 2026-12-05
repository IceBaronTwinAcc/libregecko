#include "gex/engine/script_api.h"
#include "gex/engine/script_native.h"
#include "gex/game/object.h"
#include "gex/game/player_api.h"
extern "C" {

extern "C" unsigned char *SCRIPT_TrackGXDiag(unsigned char *script, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    int dy;
    int diagonalSum;
    int diagonalDifference;
    unsigned dx;
    dx = (int)gPlayerObject->gob_xpos - (int)object->gob_xpos;
    dy = (int)gPlayerObject->gob_ypos - (int)object->gob_ypos;
    diagonalDifference = dx - dy;
    diagonalSum = dx + dy;
    if (dy > 0) {
        if (diagonalDifference > -0x100000 && diagonalDifference < 0x100000) {
            gScriptWorkRegister = 1;
            return script;
        }
        if (diagonalSum > -0x100000 && diagonalSum < 0x100000) {
            gScriptWorkRegister = -1;
            return script;
        }
        gScriptWorkRegister = 0;
        return script;
    }
    gScriptWorkRegister = 0;
    return script;
}
}