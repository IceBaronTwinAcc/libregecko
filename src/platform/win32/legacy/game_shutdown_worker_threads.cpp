#include "gex/types.h"
#include "gex/win32_types.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"

#include "gex/engine/audio_api.h"

extern "C" {

GEX_WINIMPORT void GEX_WINAPI OutputDebugStringA(const char *);
GEX_WINIMPORT int GEX_WINAPI GetExitCodeThread(HANDLE, DWORD *);

GEX_WINIMPORT int GEX_WINAPI TerminateThread(HANDLE, DWORD);
GEX_WINIMPORT int GEX_WINAPI CloseHandle(HANDLE);

void video_close_avi(void);
extern HANDLE gGameGameShutdownWorkerThreadsStateFlagSlot2;
extern HANDLE gGameGameShutdownWorkerThreadsStateFlag;
extern int gGameMainLoopState;
extern const char kStrVideoWorkerThreadShutdownTimeout[];
extern const char kStrAudioWorkerThreadShutdownTimeout[];

void game_shutdown_worker_threads(void) {
    DWORD start;
    DWORD exitCode;

    video_close_avi();
    if (gGameGameShutdownWorkerThreadsStateFlagSlot2 != 0) {
        gAudioWorkerStopRequested = 1;
        start = gex_worker_milliseconds();
        while (GetExitCodeThread(gGameGameShutdownWorkerThreadsStateFlagSlot2, &exitCode) && exitCode == 0x103UL) {
            gex_sleep(0);
            if (gex_worker_milliseconds() - start > 2000UL) {
                TerminateThread(gGameGameShutdownWorkerThreadsStateFlagSlot2, 0);
                OutputDebugStringA(kStrVideoWorkerThreadShutdownTimeout);
            }
        }
        CloseHandle(gGameGameShutdownWorkerThreadsStateFlagSlot2);
        gGameGameShutdownWorkerThreadsStateFlagSlot2 = 0;
    }
    if (gGameGameShutdownWorkerThreadsStateFlag != 0) {
        gGameMainLoopState = 2;
        start = gex_worker_milliseconds();
        while (GetExitCodeThread(gGameGameShutdownWorkerThreadsStateFlag, &exitCode) && exitCode == 0x103UL) {
            gex_sleep(0);
            if (gex_worker_milliseconds() - start > 2000UL) {
                TerminateThread(gGameGameShutdownWorkerThreadsStateFlag, 0);
                OutputDebugStringA(kStrAudioWorkerThreadShutdownTimeout);
            }
        }
        CloseHandle(gGameGameShutdownWorkerThreadsStateFlag);
        gGameGameShutdownWorkerThreadsStateFlag = 0;
    }
}
}