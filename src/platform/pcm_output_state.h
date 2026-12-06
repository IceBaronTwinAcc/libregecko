#pragma once

#include "gex/platform/audio.h"
#include "pcm_output.h"

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <mutex>

#ifdef __DREAMCAST__
void dc_spu_memload(std::uintptr_t dst, const void *src, std::size_t length);
void dc_spu_memset(std::uintptr_t dst, std::uint32_t value, std::size_t length);
#endif

struct PcmOutput {
    PcmOutput(PcmMix callback, void *userdata) : mix(callback), context(userdata) {}
    virtual ~PcmOutput() = default;

    void render(std::uint8_t *stream, std::size_t length);
    void close();
    void lock();
    void unlock();

  protected:
    virtual void stop_backend() = 0;
    std::mutex mutex;
    std::condition_variable changed;
    bool closed{};

  private:
    PcmMix mix;
    void *context;
    std::once_flag closing;
    bool locked{};
};
