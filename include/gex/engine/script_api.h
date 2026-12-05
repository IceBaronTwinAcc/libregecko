#pragma once

struct GXObject;

extern "C" {
extern void *const gScriptEventHandlersByNumber[27];
extern void *gScriptCurrentGlob;
extern int gScriptWorkRegister;
extern void *gScriptObjectToPlaceBehind;
unsigned int EVENT_ExtractUShort(unsigned char **cursor);
unsigned int SCRIPT_GetUInt(unsigned char **cursor);
[[noreturn]] void SCRIPT_ExitScriptError(char *message);
}

namespace gex {
using ScriptEventHandler = int (*)(GXObject *);

inline ScriptEventHandler script_event_handler(int eventNumber) {
    return reinterpret_cast<ScriptEventHandler>(gScriptEventHandlersByNumber[eventNumber]);
}
} // namespace gex
