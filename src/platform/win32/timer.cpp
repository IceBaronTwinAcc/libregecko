#include <windows.h>
#include <mmsystem.h>
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"

uint32_t gex_milliseconds() {
    return timeGetTime();
}
uint32_t gex_worker_milliseconds() {
    return GetTickCount();
}
void gex_sleep(uint32_t milliseconds) {
    Sleep(milliseconds);
}
