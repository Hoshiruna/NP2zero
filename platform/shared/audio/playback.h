#pragma once

#include "np2_audio.h"

#ifdef __cplusplus
extern "C" {
#endif

UINT soundmng_create(UINT rate, UINT ms);
void soundmng_destroy(void);
void soundmng_reset(void);
void soundmng_play(void);
void soundmng_stop(void);
void soundmng_write(const SINT32 *pcm, UINT frames);
void soundmng_setreverse(BOOL reverse);
BRESULT soundmng_pcmplay(enum SoundPCMNumber num, BOOL loop);
void soundmng_pcmstop(enum SoundPCMNumber num);

#ifdef __cplusplus
}
#endif
