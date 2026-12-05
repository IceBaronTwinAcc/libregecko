#include "gex/engine/debug.h"
#include "gex/game/input_record.h"

extern "C" {

extern "C" {
extern const char kInputReadAxisMouseTraceText[];
}

extern "C" unsigned int ReadAxisFromMouse() {
    TracePrintf_Debug(kInputReadAxisMouseTraceText);
    return 0;
}
}
