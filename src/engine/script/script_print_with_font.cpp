#include "gex/engine/render_api.h"
#include "gex/engine/script_native.h"
#include "gex/game/object.h"
extern "C" {
extern "C" unsigned char *SCRIPT_PrintWithFont(unsigned char *script, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    unsigned char *cursor = script;
    unsigned int font = cursor[0];
    unsigned int textIndex = cursor[1];
    script = cursor + 1;
    PrintWithFont(object->gob_xpos, object->gob_ypos, font, 0, 0, -1, object->field_ptr<char>(textIndex), object);
    return script + 1;
}
}
