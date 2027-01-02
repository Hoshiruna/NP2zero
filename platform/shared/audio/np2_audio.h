#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum SoundPCMNumber { SOUND_PCMSEEK, SOUND_PCMSEEK1, SOUND_RELAY1, SOUND_MAXPCM };

typedef void (*NP2DeviceVisitor)(const char *name, void *context);

/* Names are UTF-8. An empty name follows the system playback device. */
void np2_audio_init(void);
int np2_audio_take_error(char *message, unsigned size);
/* Return queued input milliseconds or -1 when inactive. Counters last until quit. */
int32_t np2_audio_status(uint32_t* underruns, uint32_t* dropped_blocks);
void np2_audio_quit(void);
void np2_audio_devices(NP2DeviceVisitor visit, void *context);
void np2_audio_select(const char *name);
unsigned np2_audio_open(unsigned rate, unsigned latency_ms);
void np2_audio_close(void);
void np2_audio_reset(void);
void np2_audio_play(int enabled);
void np2_audio_mute(unsigned reason, int muted);
void np2_audio_reverse(int reverse);
int np2_audio_trigger(unsigned effect, int loop);
void np2_audio_stop_effect(unsigned effect);

/* Interleaved stereo frames, with game volume already applied by the chips. */
void np2_audio_write(const int32_t *pcm, unsigned frames, unsigned hardware, unsigned floppy,
                     unsigned relay);

#ifdef __cplusplus
}
#endif
