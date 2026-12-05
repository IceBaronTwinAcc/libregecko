#include "gex/game/object.h"
#include "gex/game/ui_api.h"
#include "gex/game/object_definitions.h"

extern "C" void AddVisualScoreFromTable(void **objectData, int scoreOffsetX, int scoreOffsetY) {
    GXObject *object = reinterpret_cast<GXObject *>(objectData);
    AddVisualScore(object, kGameObjectDefinitions[object->gob_type].score, scoreOffsetX, scoreOffsetY);
}
