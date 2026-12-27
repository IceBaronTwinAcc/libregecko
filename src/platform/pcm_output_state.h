#pragma once

#include "gex/platform/audio.h"
#include "pcm_output.h"

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <mutex>

struct PcmOutput {
    PcmOutput(PcmMix callback, void *userdata) : mix(callback), context(userdata) {}
    virtual ~PcmOutput() = default;

    void render(std::uint8_t *stream, std::size_t length);
    void close();
    void lock();
    void unlock();
    void request_active(bool active);
    void set_activity_callback(bool (*callback)(void *));
    void refresh_activity();

  protected:
    virtual void stop_backend() = 0;
    virtual void set_backend_active(bool) {}
    std::mutex mutex;
    std::condition_variable changed;
    bool closed{};

  private:
    PcmMix mix;
    void *context;
    std::once_flag closing;
    bool locked{};
    bool requested_active{true};
    bool backend_active{true};
    std::mutex backend_mutex;
    bool (*activity)(void *){};
    void update_activity();
};
