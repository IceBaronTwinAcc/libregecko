#include <cstdio>
#include <cstdlib>
#include <cstdarg>

// --- crt_exit ---

extern "C" void gex_exit(int code) {
    if (code)
        std::fprintf(stderr, "GEX exited with status %d\n", code);
    std::exit(code);
}

// --- crt_generate_rand ---
extern "C" {
unsigned int gGameRandomGeneratorSeed = 1;

int crt_generate_rand(void) {
    return (((gGameRandomGeneratorSeed = gGameRandomGeneratorSeed * 214013u + 2531011u) >> 16) & 0x7fff);
}
}

// --- crt_print_formatted_stdout ---

extern "C" {

int crt_print_formatted_stdout(const char *format, ...) {
    std::va_list args;
    va_start(args, format);
    const int written = std::vfprintf(stdout, format, args);
    va_end(args);
    return written;
}
}
