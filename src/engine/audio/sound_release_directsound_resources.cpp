#include "gex/engine/audio_api.h"
#include "gex/platform/audio.h"
#include "gex/engine/music_stream.h"
#include "gex/engine/sound_worker.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include "gex/engine/globals.h"
#include <cstring>

extern "C" {
extern int gAudioDirectSoundResourcesReleased;
extern int gAudioStreamWaitFlag;
extern int gAudioDeviceOpen;

extern unsigned char gMusicStreamOutputBuffer[];
extern uint32_t gMusicStreamSeekOffset;

extern char gAudioSoundReleaseDirectsoundResourcesValue[];
extern char gAudioDirectSoundReleaseDiagnostic[];
void sound_release_directsound_resources(int enable) {
    const gex::AudioStreamGuard lock;
    uint32_t n1;
    void *firstRegion;
    uint32_t n2;
    void *secondRegion;
    uint32_t write;
    if (!gAudioDirectSoundResourcesReleased) {
        gAudioDirectSoundResourcesReleased += 1;
        if (enable) {
            if (gAudioStreamWaitFlag) {
                do {
                    if (!audio_open(&gAudioDevice))
                        break;
                    if (gAudioDevice) {
                        audio_release(gAudioDevice);
                        gAudioDevice = 0;
                    }
                } while (
                    audio_retry_open(gAudioSoundReleaseDirectsoundResourcesValue, gAudioDirectSoundReleaseDiagnostic));
                if (gAudioDevice) {
                    if (gAudioDeviceOpen) {
                        if (!audio_create(gAudioDevice, 0x5622, 0x5622, &music_stream_audio_buffer) &&
                            !audio_map(music_stream_audio_buffer, 0, 0x5622, &firstRegion, &n1, &secondRegion, &n2)) {
                            memcpy(firstRegion, gMusicStreamOutputBuffer, 0x5622);
                            audio_unmap(music_stream_audio_buffer, firstRegion, n1, secondRegion, n2);
                            audio_seek(music_stream_audio_buffer, gMusicStreamSeekOffset);
                            audio_volume(music_stream_audio_buffer, gMusicAppliedVolume);
                        }
                    }
                }
            }
        } else {
            gAudioStreamWaitFlag = 0;
            gAudioDeviceOpen = 0;
            if (gAudioDevice) {
                gAudioStreamWaitFlag = 1;
                if (music_stream_audio_buffer) {
                    gAudioDeviceOpen = 1;
                    audio_position(music_stream_audio_buffer, &gMusicStreamSeekOffset, &write);
                }
                for (n1 = 0; n1 < 8; n1++) {
                    if (gSoundVoiceBuffers[n1]) {
                        audio_release(gSoundVoiceBuffers[n1]);
                        gSoundVoiceBuffers[n1] = 0;
                    }
                }
                if (gVoiceEffectBuffer) {
                    audio_release(gVoiceEffectBuffer);
                    gVoiceEffectBuffer = 0;
                }
                if (music_stream_audio_buffer) {
                    audio_release(music_stream_audio_buffer);
                    music_stream_audio_buffer = 0;
                }
                if (gSoundPreviewBuffer) {
                    audio_release(gSoundPreviewBuffer);
                    gSoundPreviewBuffer = 0;
                }
                audio_release(gAudioDevice);
                gAudioDevice = 0;
            }
        }
        gAudioDirectSoundResourcesReleased = 0;
    }
}
}
