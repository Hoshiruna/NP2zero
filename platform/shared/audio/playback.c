#include <compiler.h>
#include <pccore.h>
#include "playback.h"

void soundmng_write(const SINT32 *pcm, UINT frames) {
	np2_audio_write(pcm, frames, np2cfg.MOTORVOL, np2cfg.fddSndVol, np2cfg.boardSndVol);
}

void soundmng_play(void) { np2_audio_play(1); }
void soundmng_stop(void) { np2_audio_play(0); }
void soundmng_reset(void) { np2_audio_reset(); }
void soundmng_setreverse(BOOL reverse) { np2_audio_reverse(reverse); }

BRESULT soundmng_pcmplay(enum SoundPCMNumber num, BOOL loop) {
	return np2_audio_trigger(num, loop) ? SUCCESS : FAILURE;
}

void soundmng_pcmstop(enum SoundPCMNumber num) { np2_audio_stop_effect(num); }
