#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>

struct PcmOutput;
using PcmMix = void (*)(void *userdata, std::uint8_t *stream, std::size_t length);
using PcmHandle = std::shared_ptr<PcmOutput>;

constexpr unsigned pcm_output_rate = 22050;

PcmHandle pcm_open(PcmMix mix, void *context);
// Keep a handle copy alive on each calling thread. Close drains the callback,
// but existing and future lock/unlock pairs on live handles remain valid.
// The callback must not call these functions on its own output.
void pcm_close(const PcmHandle &output);
void pcm_lock(const PcmHandle &output);
void pcm_unlock(const PcmHandle &output);
// Applied after client unlock so backend callbacks can drain.
void pcm_set_active(const PcmHandle &output, bool active);
void pcm_poll_idle();
