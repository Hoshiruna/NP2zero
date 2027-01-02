/**
 * @file	sound.h
 * @brief	Interface of the sound
 */

#pragma once

#ifndef SOUNDCALL
#define	SOUNDCALL
#endif

#if !defined(DISABLE_SOUND)

typedef void (SOUNDCALL * SOUNDCB)(void *hdl, SINT32 *pcm, UINT count);

typedef struct {
	UINT	rate;
	UINT32 fraction; /* Fraction of a sample, in units of 1 / clockbase. */
	UINT32	clockbase;
	UINT32	minclock;
	UINT32	lastclock;
} SOUNDCFG;


#ifdef __cplusplus
extern "C" {
#endif

extern	SOUNDCFG	soundcfg;

BRESULT sound_create(UINT rate, UINT ms);
void sound_destroy(void);

void sound_reset(void);
void sound_sync_before_clock_change(void);
void sound_changeclock(void);
void sound_streamregist(void *hdl, SOUNDCB cbfn);

void sound_sync(void);


#if defined(SUPPORT_WAVEREC)
BRESULT sound_recstart(const OEMCHAR *filename);
BRESULT sound_recstop(void);
BOOL sound_isrecording(void);
#endif

#ifdef __cplusplus
}
#endif

#else

	#define sound_reset()
	#define sound_sync_before_clock_change()
	#define sound_changeclock()
	#define sound_sync()

#endif

