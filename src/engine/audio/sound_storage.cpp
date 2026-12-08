#include "gex/platform/audio.h"
#include "gex/engine/music_stream.h"

namespace {
gex::SoundEngineBackend *sound_engine;
}

void gex::bind_sound_engine(SoundEngineBackend *backend) {
    sound_engine = backend;
}

gex::SoundEngineBackend *gex::active_sound_engine() {
    return sound_engine;
}

extern "C" {
int gAudioEffectsEnabledOption = 1, gAudioVoiceEnabledOption = 1, gAudioMusicEnabledOption = 1;
unsigned int gAudioSoundEffectsVolume = 100, gAudioVoiceVolume = 100, gAudioMusicVolume = 80;
int gAudioSoundEffectsPlaybackEnabled = 1, gAudioVoiceEffectsPlaybackEnabled = 1, gAudioMusicPlaybackEnabled = 1;
int gMenuMainStateFlag, gLevelObjectListEnd, gLevelLoadedObjectListEnd;
AudioDevice *gAudioDevice;
AudioBuffer *gVoiceEffectBuffer, *gSoundPreviewBuffer, *gSoundVoiceBuffers[8], *music_stream_audio_buffer;
void *gMusicStreamFileHandle;
int gSoundVoiceSlotIndex, gSoundEffectsVolume, voice_playback_state, gMusicPlaybackVolume, gSoundPreviewIndex;
int gMusicStreamReady, gMusicPlaybackPaused;
int gAudioRepeatedSoundThrottleCounter, gAudioTransitionSoundThrottleCounter, gVoiceEffectRequestPending,
    gAudioWorkerStopRequested, gGameIsPaused;
int gVFXTable[2];
int gCurrentVoiceSituationSet, gAudioCurrentVoiceResource, gAudioVoiceSituationHistoryCount, gVfxVoiceEffectSlotIndex,
    gAudioVoiceInnerCounter;
int gAudioVoiceEffectLoadPending, gVfxForcedSituationPending, gAudioRecentlyPlayedVoiceIds[2], gNumPlayingVoices;
// The producer indexes slots 1..32; the consumer starts at slot 1 and indexes 0..31.
int gVoiceQueueStorage[65];
int gIsVFXPlaying, gVfxForcedSituationId, gAudioActiveVoiceEffectIds[2];
int gAudioLoadedVoiceCount = 150;
char kStrAudioRuntimeVoiceSituationOutRange[] = "ERROR: vsit #%ld out of range!!!\n";
char kStrAudioRuntimeVoicefxOutRange[] = "ERROR: voicefx #%ld out of range!!!\n";
extern const char kStrAudioRuntimeBadVoiceIndex[] = "ERROR: Bad Voice Index!!!\n";
int32_t gMusicWorkerStopRequested, gMusicAppliedVolume, gMusicLoopOffset, gMusicStreamDrainPending;
uint32_t gMusicStreamWriteOffset, gMusicStreamReadOffset, gMusicPlaybackOffset;
int music_stream_buffer_half_state;
unsigned char gMusicStreamInputBuffer[0x10000];
char kStrAudioSoundDebugFormat[] = "Snd %d\n";
extern const char kStrAudioRuntimeVFXGex3VFX[] = "VFX\\GEX%.3d.VFX";
extern const char kStrAudioRuntimeMUSGex3MUS[] = "MUS\\GEX%.3d.MUS";
extern const char kStrAudioRuntimeCouldNotCreateDirectSound[] = "Could not create Direct Sound Object\n";
char kStrAudioRuntimeDirectSoundLockFailed[] = "DS lock failed\n";
char kStrAudioRuntimeDirectSoundGetCurrentPositionFailed[] = "DS GetCurrentPosition failed\n";
extern const char kStrAudioRuntimeDirectSoundReadFileFailed[] = "DS ReadFile failed\n";
extern const char kStrAudioRuntimeDirectSoundLock2Failed[] = "DS Lock 2 failed\n";
extern const char kStrAudioRuntimeDirectSoundLock3Failed[] = "DS Lock 3 failed\n";
extern const char kStrAudioRuntimeDirectSoundRead2Failed[] = "DS Read 2 failed\n";
extern const char kStrAudioRuntimeDirectSoundFileOpenFailed[] = "DS FileOpen failed %d\n";
extern const char kStrAudioRuntimeUnknownSoundNumUsed[] = "Unknown Sound Num Used %d";
extern const int gMusicLoopOffsets[][2] = {
    {100, 0}, {27, 1088611}, {24, 1958336}, {118, 0},     {78, 243456}, {127, 0},      {134, 3352890}, {98, 286425},
    {237, 0}, {15, 399232},  {12, 158332},  {117, 0},     {76, 814169}, {126, 0},      {39, 703090},   {36, 411952},
    {119, 0}, {83, 502720},  {128, 0},      {61, 0},      {59, 572417}, {121, 0},      {92, 930831},   {130, 0},
    {50, 0},  {48, 187392},  {120, 0},      {85, 192689}, {129, 0},     {110, 119040}, {137, 0},       {141, 0},
    {122, 0}, {89, 0},       {131, 0},      {239, 0},     {202, 0},     {112, 306985}, {0, 0}};
}
