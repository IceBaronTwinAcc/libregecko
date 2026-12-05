#pragma once

#include "gex/game/globals.h"
#include "gex/game/string_resources.h"
extern "C" {
int crt_generate_rand(void);
void TracePrintf_Debug(const char *formatString, ...);
void WinShowError(int type, const char *format, ...);
}
