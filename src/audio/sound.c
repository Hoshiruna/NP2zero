/**
 * @file	sound.c
 * @brief	Implementation of the sound
 */

#include <compiler.h>
#include <audio/sound.h>
#include <cpucore.h>
#include <pccore.h>
#include <devices/io/iocore.h>
#include "sndcsec.h"
#include <audio/beep.h>
#include <soundmng.h>
#if defined(SUPPORT_WAVEREC)
#include <common/wavefile.h>
#endif	/* defined(SUPPORT_WAVEREC) */

	SOUNDCFG	soundcfg;


#define	STREAM_CBMAX	16

typedef struct {
	void	*hdl;
	SOUNDCB	cbfn;
} CBTBL;

typedef struct {
	SINT32	*buffer;
	SINT32	*ptr;
	UINT	samples;
	UINT	remain;
#if defined(SUPPORT_WAVEREC)
	WAVEFILEH rec;
#endif	/* defined(SUPPORT_WAVEREC) */
	CBTBL	*cbreg;
	CBTBL	cb[STREAM_CBMAX];
} SNDSTREAM;

static	SNDSTREAM	sndstream;

static void streamreset(void) {

	SNDCSEC_ENTER;
	sndstream.ptr = sndstream.buffer;
	sndstream.remain = sndstream.samples;
	sndstream.cbreg = sndstream.cb;
	SNDCSEC_LEAVE;
}

static void streamprepare(UINT samples) {

	CBTBL	*cb;
	UINT	count;

	count = MIN(sndstream.remain, samples);
	if (count) {
		ZeroMemory(sndstream.ptr, count * 2 * sizeof(SINT32));
		cb = sndstream.cb;
		while(cb < sndstream.cbreg) {
			cb->cbfn(cb->hdl, sndstream.ptr, count);
			cb++;
		}
		sndstream.ptr += count * 2;
		sndstream.remain -= count;
	}
}


#if defined(SUPPORT_WAVEREC)
// ---- wave rec

/**
 * Starts recording
 * @param[in] lpFilename The filename
 * @retval SUCCESS If succeeded
 * @retval FAILURE If failed
 */
BRESULT sound_recstart(const OEMCHAR *lpFilename)
{
	WAVEFILEH rec;

	sound_recstop();
	if (sndstream.buffer == NULL)
	{
		return FAILURE;
	}
	rec = wavefile_create(lpFilename, soundcfg.rate, 16, 2);
	sndstream.rec = rec;
	if (rec)
	{
		return SUCCESS;
	}
	return FAILURE;
}

/**
 * Stops recording
 */
BRESULT sound_recstop(void)
{
	WAVEFILEH rec;

	rec = sndstream.rec;
	sndstream.rec = NULL;
	return wavefile_close(rec);
}

/**
 * is recording?
 * @retval TRUE Yes
 */
BOOL sound_isrecording(void)
{
	return (sndstream.rec != NULL) ? TRUE : FALSE;
}

/**
 * write
 * @param[in] samples The count of samples
 */
static void streamfilewrite(UINT nSamples)
{
	UINT nCount;
	SINT32 buf32[2 * 512];
	CBTBL *cb;
	UINT8 buf[2 * 512][2];
	UINT r;
	UINT i;
	SINT32 nSample;

	while (nSamples)
	{
		nCount = MIN(nSamples, 512);
		memset(buf32, 0, nCount * 2 * sizeof(buf32[0]));
		cb = sndstream.cb;
		while (cb < sndstream.cbreg)
		{
			cb->cbfn(cb->hdl, buf32, nCount);
			cb++;
		}
		r = MIN(sndstream.remain, nCount);
		if (r)
		{
			memcpy(sndstream.ptr, buf32, r * 2 * sizeof(buf32[0]));
			sndstream.ptr += r * 2;
			sndstream.remain -= r;
		}
		for (i = 0; i < nCount * 2; i++)
		{
			nSample = buf32[i];
			if (nSample > 32767)
			{
				nSample = 32767;
			}
			else if (nSample < -32768)
			{
				nSample = -32768;
			}
			// little endianなので satuation_s16は使えない
			buf[i][0] = (UINT8)nSample;
			buf[i][1] = (UINT8)(nSample >> 8);
		}
		wavefile_write(sndstream.rec, buf, nCount * 2 * sizeof(buf[0]));
		nSamples -= nCount;
	}
}

#endif	/* defined(SUPPORT_WAVEREC) */


// ----

BRESULT sound_create(UINT rate, UINT ms) {

	UINT	samples;

	ZeroMemory(&sndstream, sizeof(sndstream));
	switch(rate) {
		case 11025:
		case 22050:
		case 44100:
		case 48000:
		case 88200:
		case 96000:
		case 176400:
		case 192000:
			break;

		default:
			return(FAILURE);
	}
	samples = soundmng_create(rate, ms);
	if (samples == 0) {
		goto scre_err1;
	}
	soundmng_reset();

	ZeroMemory(&soundcfg, sizeof(soundcfg));
	soundcfg.rate = rate;

	sndstream.buffer = (SINT32 *)_MALLOC(samples * 2 * sizeof(SINT32), "stream");
	if (sndstream.buffer == NULL) {
		goto scre_err2;
	}
	sndstream.samples = samples;

	if (pccore.realclock)
		sound_changeclock();

	if (!SNDCSEC_INIT) {
		_MFREE(sndstream.buffer);
		sndstream.buffer = NULL;
		goto scre_err2;
	}
	streamreset();
	return(SUCCESS);

scre_err2:
	soundmng_destroy();

scre_err1:
	return(FAILURE);
}

void sound_destroy(void) {

	if (sndstream.buffer) {
#if defined(SUPPORT_WAVEREC)
		sound_recstop();
#endif	/* defined(SUPPORT_WAVEREC) */
		soundmng_stop();
		streamreset();
		soundmng_destroy();
		SNDCSEC_TERM;
		_MFREE(sndstream.buffer);
		sndstream.buffer = NULL;
	}
}

static UINT32 current_clock(void)
{
	return CPU_CLOCK + CPU_BASECLOCK - CPU_REMCLOCK;
}

void sound_reset(void) {

	if (sndstream.buffer) {
		soundmng_reset();
		streamreset();
		soundcfg.lastclock = current_clock();
		soundcfg.fraction = 0;
		beep_eventreset();
	}
}

void sound_changeclock(void)
{
	if(!sndstream.buffer) {
		return;
	}
	const UINT32 oldclock = soundcfg.clockbase;
	if(oldclock) {
		const UINT64 scaled = (UINT64)soundcfg.fraction * pccore.realclock;
		soundcfg.fraction = (UINT32)((scaled + oldclock / 2) / oldclock);
	}
	soundcfg.clockbase = pccore.realclock;
	soundcfg.minclock = (UINT32)(2ULL * pccore.realclock / soundcfg.rate);
	soundcfg.lastclock = current_clock();
}

void sound_streamregist(void *hdl, SOUNDCB cbfn) {

	if (sndstream.buffer) {
		if ((cbfn) &&
			(sndstream.cbreg < (sndstream.cb + STREAM_CBMAX))) {
			sndstream.cbreg->hdl = hdl;
			sndstream.cbreg->cbfn = cbfn;
			sndstream.cbreg++;
		}
	}
}


// ----

static void sync_stream(UINT32 minclock)
{
	if(!sndstream.buffer || !soundcfg.clockbase) {
		return;
	}
	const UINT32 now = current_clock();
	const UINT32 elapsed = now - soundcfg.lastclock;
	if(elapsed < minclock) {
		return;
	}
	/* Carry the remainder across syncs, including a partial sample at a clock change. */
	const UINT64 scaled = (UINT64)elapsed * soundcfg.rate + soundcfg.fraction;
	UINT remaining = (UINT)(scaled / soundcfg.clockbase);
	const UINT32 fraction = (UINT32)(scaled % soundcfg.clockbase);

	/* Only the emulation thread advances chip time. Submit complete blocks,
	   including when a single sync spans more than one output block. */
	SNDCSEC_ENTER;
	while (remaining) {
		UINT count = MIN(remaining, sndstream.remain);
#if defined(SUPPORT_WAVEREC)
		if (sndstream.rec)
			streamfilewrite(count);
		else
#endif
			streamprepare(count);
		if (!sndstream.remain) {
			soundmng_write(sndstream.buffer, sndstream.samples);
			sndstream.ptr = sndstream.buffer;
			sndstream.remain = sndstream.samples;
		}
		remaining -= count;
	}
	soundcfg.lastclock = now;
	soundcfg.fraction = fraction;
	beep_eventreset();
	SNDCSEC_LEAVE;
}

void sound_sync(void)
{
	sync_stream(soundcfg.minclock);
}

void sound_sync_before_clock_change(void)
{
	sync_stream(0);
}
