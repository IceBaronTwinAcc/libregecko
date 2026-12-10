#include "gex/platform/timer.h"
#include "gex/platform/fs.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <csignal>
#endif

void gex_debug_break() {
#ifdef _WIN32
    DebugBreak();
#else
    std::raise(SIGTRAP);
#endif
}
