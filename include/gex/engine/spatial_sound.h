#pragma once

#include <stdint.h>

extern "C" void SND_PlayObSound(void *, int32_t, int32_t, int32_t);
extern "C" void snd_play_object_sound_default(void **object, int soundId);
