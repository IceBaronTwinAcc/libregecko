#include "gex/engine/fixed_arithmetic.h"
extern "C" int EVENT_ExtractShort(unsigned char **byteCursor) {
    unsigned short value = ((*byteCursor)[1] << 8) | (*byteCursor)[0];
    *byteCursor += 2;
    return gex::signed_half_value(value);
}