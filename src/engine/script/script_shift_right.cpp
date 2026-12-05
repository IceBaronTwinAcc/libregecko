#include "gex/engine/script_api.h"
#include "gex/engine/script_native.h"
typedef unsigned char byte;
// SCRIPT_ShiftRight: SAR proves the work-register operation is signed.
// This legacy expression is defined in C++ for counts below 32. The verified
// x86 SAR instruction masks CL for all byte values; do not assume that on another target.
extern "C" {
extern "C" unsigned char *script_advance_cursor(unsigned char *cursor, void *script_object) {
    gScriptWorkRegister >>= *cursor++;
    return cursor;
}
}
