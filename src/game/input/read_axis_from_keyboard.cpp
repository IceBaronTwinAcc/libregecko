#include "gex/engine/debug.h"
#include "gex/game/input_record.h"

extern "C" {

extern "C" {
extern const char kInputReadAxisKeyboardTraceText[];
}

extern "C" unsigned int ReadAxisFromKeyboard() {
    TracePrintf_Debug(kInputReadAxisKeyboardTraceText);
    return 0;
}
}
