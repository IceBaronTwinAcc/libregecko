#include "gex/platform/timer.h"
#include "gex/platform/fs.h"

#include <csignal>

void gex_debug_break() {
    std::raise(SIGTRAP);
}
