#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include <cstdarg>

// --- win_show_error ---
extern "C" void gex_show_window_error(int type, const char *, std::va_list);
extern "C" void WinShowError(int type, const char *format, ...) {
    std::va_list args;
    va_start(args, format);
    gex_show_window_error(type, format, args);
    va_end(args);
}
