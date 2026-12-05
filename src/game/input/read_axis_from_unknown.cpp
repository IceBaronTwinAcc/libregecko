#include "gex/engine/debug.h"
#include "gex/game/input_record.h"

extern "C" {

extern "C" {
extern const char kInputReadAxisUnknownTraceText[];
}

extern "C" unsigned int ReadAxisFromUnknown() {
    TracePrintf_Debug(kInputReadAxisUnknownTraceText);
    return 0;
}
}
