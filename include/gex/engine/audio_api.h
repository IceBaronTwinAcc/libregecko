#pragma once

#include <cstdint>

#include "gex/platform/audio.h"

extern "C" {
extern AudioDevice *gAudioDevice;
extern AudioBuffer *gVoiceEffectBuffer;
extern AudioBuffer *gSoundPreviewBuffer;
extern AudioBuffer *gSoundVoiceBuffers[8];
extern AudioBuffer *music_stream_audio_buffer;
extern void *gMusicStreamFileHandle;

extern int gAudioRepeatedSoundThrottleCounter;
extern int gAudioTransitionSoundThrottleCounter;
extern int gAudioEffectsEnabledOption;
extern int gAudioVoiceEnabledOption;
extern int gAudioMusicEnabledOption;
extern unsigned int gAudioSoundEffectsVolume;
extern unsigned int gAudioVoiceVolume;
extern unsigned int gAudioMusicVolume;
extern int gAudioSoundEffectsPlaybackEnabled;
extern int gAudioVoiceEffectsPlaybackEnabled;
extern int gAudioMusicPlaybackEnabled;
extern int gAudioLoadedVoiceCount;
extern int gAudioCurrentVoiceResource;
extern int gAudioVoiceSituationHistoryCount;
extern int gSoundVoiceSlotIndex;
extern int gSoundEffectsVolume;
extern int voice_playback_state;
extern int gMusicPlaybackVolume;
extern int gSoundPreviewIndex;
extern int gMusicStreamReady;
extern int gMusicPlaybackPaused;
extern int gVoiceEffectRequestPending;
extern int gAudioWorkerStopRequested;
extern int gGameIsPaused;
extern int gVFXTable[2];
extern int gCurrentVoiceSituationSet;
extern int gVfxVoiceEffectSlotIndex;
extern int gAudioVoiceEffectLoadPending;
extern int gVfxForcedSituationPending;
extern int gVfxForcedSituationId;
extern int gAudioVoiceInnerCounter;
extern int gAudioActiveVoiceEffectIds[2];
extern int gNumPlayingVoices;
extern int gVoiceQueueStorage[65];
extern int music_stream_buffer_half_state;
extern const std::uint16_t *const gAudioVoiceSituationSequences[119];

int VFX_Play(int voiceId);
void VSIT_PlayVoiceSituation(int situationId);
void SND_PlayPreviewSound(int sound, int volume);
void SND_PlaySoundNoPosition(int soundId, int volume);
void MUS_SetMusicPlaying(int isPlaying);
void MUS_Stop(void);
int VFX_IsPlaying(void);
int VFX_VoiceFinished(void);
void VSIT_ForceVoiceSituation(unsigned int voice);
unsigned int VSIT_ForcedVoiceSituationReady(void);
void VSIT_MarkForPlay(int voiceEffectId, int voiceSetId);
void VSIT_UnforceVoiceSituation(void);
void gex_music_set_pause_fade(int gain, int fading);
int gex_music_effective_volume(void);
int gex_music_pause_fading(void);
}
