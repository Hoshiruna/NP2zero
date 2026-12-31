#ifndef	NP2_SDL_SOUNGMNG_H__
#define	NP2_SDL_SOUNGMNG_H__

#include <compiler.h>

enum {
	SNDDRV_NODRV,
	SNDDRV_SDL,
	SNDDRV_DRVMAX
};

UINT8 snddrv_drv2num(const char *);
const char *snddrv_num2drv(UINT8);

#if !defined(NOSOUND)
	#include <audio/playback.h>

BRESULT soundmng_initialize(void);
void soundmng_deinitialize(void);

#else	/* NOSOUND */

#define soundmng_create(rate, ms)	0
#define	soundmng_destroy()
#define	soundmng_reset()
#define	soundmng_play()
#define	soundmng_stop()
#define soundmng_write(pcm, frames)
#define	soundmng_setreverse(reverse)

#define	soundmng_pcmplay(num, loop)
#define	soundmng_pcmstop(num)

#define	soundmng_initialize()		np2cfg.SOUND_SW = 0, FAILURE
#define	soundmng_deinitialize()


#endif	/* !NOSOUND */

#endif	/* NP2_SDL_SOUNGMNG_H__ */
