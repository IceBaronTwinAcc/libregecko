#include "gex/engine/debug.h"
#include "gex/game/input_record.h"

extern "C" {

extern "C" {
extern const char kInputReadAxisAnalogTraceText[];
}

extern "C" unsigned int ReadAxisFromAnalog() {
    TracePrintf_Debug(kInputReadAxisAnalogTraceText);
    return 0;
}
}
