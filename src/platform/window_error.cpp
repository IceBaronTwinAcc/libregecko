#include "gex/platform/video.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>

extern "C" {
int gWindowErrorType;
unsigned gWindowErrorLoggingEnabled;
void gex_debug_message(const char *format, std::va_list args) {
    if (gWindowErrorLoggingEnabled)
        std::vfprintf(stderr, format, args);
}

void gex_show_window_error(int type, const char *format, std::va_list args) {
    gWindowErrorType = type;
    char text[1024];
    if (std::vsnprintf(text, sizeof(text), format, args) < 0)
        std::snprintf(text, sizeof(text), "%s", format);
    std::fprintf(stderr, "%s\n", text);
    if (gex_platform_show_error_dialog(type, text)) {
        gWindowErrorType = 0;
        return;
    }
    if (type != 0)
        std::exit(EXIT_FAILURE);
    gWindowErrorType = 0;
}
}
