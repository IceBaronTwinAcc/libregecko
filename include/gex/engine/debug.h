#pragma once

extern "C" {
void TracePrintf_Debug(const char *format, ...);
void assert_fail(const char *format, ...);
int UTL_ReallyRandom(int range);
unsigned int UTL_ReallyRandom32(void);
}
