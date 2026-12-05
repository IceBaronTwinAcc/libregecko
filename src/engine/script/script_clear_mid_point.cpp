#include "gex/engine/script_native.h"
extern "C" {
extern "C" void ClearStartDoor(void);
extern "C" unsigned char *SCRIPT_ClearMidPoint(unsigned char *script, void *script_object) {
    ClearStartDoor();
    return script;
}
}
