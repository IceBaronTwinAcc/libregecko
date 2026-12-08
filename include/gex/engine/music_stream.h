#pragma once

#include <stdint.h>

extern "C" {
extern void *gMusicStreamFileHandle;
extern uint32_t gMusicStreamWriteOffset, gMusicStreamReadOffset, gMusicPlaybackOffset;
extern int32_t gMusicWorkerStopRequested, gMusicAppliedVolume, gMusicLoopOffset, gMusicStreamDrainPending;
extern unsigned char gMusicStreamInputBuffer[0x10000];

void music_copy_stream_to_playback_buffer(int);
void music_refill_stream_buffer();
void SoundThreadOpenMusic();
void SoundThreadCloseMusic();
}
