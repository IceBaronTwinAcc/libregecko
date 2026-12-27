#include <kos/mutex.h>

// Older GCC runtimes call this symbol; newer KOS provides only an inline lock.
// Keep it weak so an older KOS library can still supply its own implementation.
extern "C" int gex_kos_mutex_lock(mutex_t *mutex) asm("_mutex_lock");

extern "C" __attribute__((weak)) int gex_kos_mutex_lock(mutex_t *mutex) {
    return mutex_lock_timed(mutex, 0);
}
