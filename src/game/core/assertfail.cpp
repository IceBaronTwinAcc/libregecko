#include <cstdarg>

extern "C" void gex_debug_message(const char *, std::va_list);
extern "C" void assert_fail(const char *format, ...) {
    std::va_list args;
    va_start(args, format);
    gex_debug_message(format, args);
    va_end(args);
}
