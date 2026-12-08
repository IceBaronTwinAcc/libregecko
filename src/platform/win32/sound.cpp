#include <windows.h>
#include <mmsystem.h>
#include <dsound.h>
#include "gex/platform/audio.h"

#include <atomic>
#include <cmath>
#include <cstring>

extern "C" void *gMainWindowHandle;

static std::atomic<int> g_win32_master_volume_pct{100};

static IDirectSound *native(AudioDevice *device) {
    return reinterpret_cast<IDirectSound *>(device);
}
static IDirectSoundBuffer *native(AudioBuffer *buffer) {
    return reinterpret_cast<IDirectSoundBuffer *>(buffer);
}

int audio_open(AudioDevice **result) {
    sndPlaySoundA(nullptr, 0);
    Sleep(500);
    *result = nullptr;
    IDirectSound *device = nullptr;
    auto status = DirectSoundCreate(nullptr, &device, nullptr);
    if (FAILED(status))
        return -1;
    status = device->SetCooperativeLevel(static_cast<HWND>(gMainWindowHandle), DSSCL_NORMAL);
    if (FAILED(status)) {
        device->Release();
        return -1;
    }
    *result = reinterpret_cast<AudioDevice *>(device);
    return 0;
}

void audio_release(AudioDevice *device) {
    native(device)->Release();
}
void audio_release(AudioBuffer *buffer) {
    native(buffer)->Release();
}

int audio_create(AudioDevice *device, uint32_t bytes, uint32_t rate, AudioBuffer **result) {
    *result = nullptr;
    if (!device)
        return -1;
    WAVEFORMATEX format{WAVE_FORMAT_PCM, 1, rate, rate, 1, 8, 0};
    DSBUFFERDESC desc{};
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DSBCAPS_LOCSOFTWARE | DSBCAPS_CTRLDEFAULT;
    desc.dwBufferBytes = bytes;
    desc.lpwfxFormat = &format;
    IDirectSoundBuffer *buffer = nullptr;
    if (native(device)->CreateSoundBuffer(&desc, &buffer, nullptr) != DS_OK)
        return -1;
    *result = reinterpret_cast<AudioBuffer *>(buffer);
    return 0;
}

int audio_status(AudioBuffer *buffer, uint32_t *flags) {
    DWORD status = 0;
    if (native(buffer)->GetStatus(&status) != DS_OK)
        return -1;
    *flags = ((status & DSBSTATUS_PLAYING) ? audio_playing : 0) | ((status & DSBSTATUS_LOOPING) ? audio_looping : 0);
    return 0;
}

int audio_position(AudioBuffer *buffer, uint32_t *play, uint32_t *write) {
    DWORD play_pos{}, write_pos{};
    if (native(buffer)->GetCurrentPosition(&play_pos, &write_pos) != DS_OK)
        return -1;
    *play = play_pos;
    *write = write_pos;
    return 0;
}

int audio_map(AudioBuffer *buffer, uint32_t offset, uint32_t bytes, void **first, uint32_t *first_bytes, void **second,
              uint32_t *second_bytes, bool recover) {
    auto *playback = native(buffer);
    DWORD n1{}, n2{};
    auto status = playback->Lock(offset, bytes, first, &n1, second, &n2, 0);
    if (status == DSERR_BUFFERLOST && recover) {
        playback->Restore();
        status = playback->Lock(offset, bytes, first, &n1, second, &n2, 0);
    }
    if (status != DS_OK)
        return -1;
    *first_bytes = n1;
    *second_bytes = n2;
    return 0;
}

int audio_unmap(AudioBuffer *buffer, void *first, uint32_t first_bytes, void *second, uint32_t second_bytes) {
    return native(buffer)->Unlock(first, first_bytes, second, second_bytes) == DS_OK ? 0 : -1;
}

int audio_upload(AudioBuffer *buffer, uint32_t offset, const void *data, uint32_t bytes, bool recover) {
    if (!buffer || (bytes && !data))
        return -1;
    if (!bytes)
        return 0;
    void *first = nullptr, *second = nullptr;
    uint32_t first_bytes = 0, second_bytes = 0;
    const auto result = audio_map(buffer, offset, bytes, &first, &first_bytes, &second, &second_bytes, recover);
    if (result != 0)
        return result;
    if (first_bytes)
        std::memcpy(first, data, first_bytes);
    if (second_bytes)
        std::memcpy(second, static_cast<const unsigned char *>(data) + first_bytes, second_bytes);
    return audio_unmap(buffer, first, first_bytes, second, second_bytes);
}

int audio_play(AudioBuffer *buffer, bool loop) {
    return native(buffer)->Play(0, 0, loop ? DSBPLAY_LOOPING : 0) == DS_OK ? 0 : -1;
}

int audio_seek(AudioBuffer *buffer, uint32_t position) {
    return native(buffer)->SetCurrentPosition(position) == DS_OK ? 0 : -1;
}

int audio_stop(AudioBuffer *buffer) {
    return native(buffer)->Stop() == DS_OK ? 0 : -1;
}
int audio_volume(AudioBuffer *buffer, int32_t level) {
    const int pct = g_win32_master_volume_pct.load(std::memory_order_relaxed);
    if (pct <= 0)
        return native(buffer)->SetVolume(DSBVOLUME_MIN) == DS_OK ? 0 : -1;
    int32_t effective = level;
    if (pct < 100) {
        const int32_t offset = static_cast<int32_t>(std::lround(2000.0 * std::log10(static_cast<double>(pct) / 100.0)));
        effective += offset;
        if (effective < DSBVOLUME_MIN)
            effective = DSBVOLUME_MIN;
    }
    return native(buffer)->SetVolume(effective) == DS_OK ? 0 : -1;
}
void audio_set_master_volume(int percent) {
    if (percent < 0)
        percent = 0;
    else if (percent > 100)
        percent = 100;
    g_win32_master_volume_pct.store(percent, std::memory_order_relaxed);
}
int audio_pan(AudioBuffer *buffer, int32_t pan) {
    return native(buffer)->SetPan(pan) == DS_OK ? 0 : -1;
}

bool audio_retry_open(const char *message, const char *title) {
    return MessageBoxA(nullptr, message, title, MB_RETRYCANCEL | MB_ICONWARNING | MB_TASKMODAL) == IDRETRY;
}
