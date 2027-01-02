#include <compiler.h>
#include "host_internal.h"
#include "np2.h"
#include "joymng.h"
#include "inputmng.h"
#include "scrnmng.h"
#include "taskmng.h"
#include <core/np2_session.h>
#include <pccore.h>
#include <timing.h>
#if defined(SUPPORT_IA32_HAXM)
#include <cpu/i386hax/haxcore.h>
#endif

enum { MAX_FRAME_SKIP = 12 };
static UINT frames;
static UINT draw_phase;
static UINT wait_for;
static UINT frame_limit;

void np2_sdl_reset_pacing(void) {
	frames = 0;
	draw_phase = 0;
	wait_for = 0;
	frame_limit = 1;
	timing_reset();
#if defined(SUPPORT_ASYNC_CPU)
	pccore_asynccpu_initialize();
	pccore_asynccpu_updatesettings(np2cfg.asynclvl);
	if((inputmng_fast_forward() || !np2cfg.asynccpu) && pccore.maxmultiple && pccore.multiple != pccore.maxmultiple) {
		pccore_set_multiplier(pccore.maxmultiple);
	}
#endif
}

static void carry_late_frames(UINT late)
{
#if defined(NP2_HOST_SHARED)
	timing_setcount(MIN(late, np2oscfg.cpustabf));
#else
	timing_setcount(late < MAX_FRAME_SKIP ? late : 0);
#endif
}

static int32_t finish_interval(UINT target) {
	const UINT elapsed = timing_getcount();
	if(elapsed < target) {
#if defined(SUPPORT_IA32_HAXM)
		if (np2hax.enable && np2haxcore.I_ratio > 1)
			np2haxcore.I_ratio--;
#endif
		return NP2_HOST_WAIT;
	}
#if defined(SUPPORT_IA32_HAXM)
	if (np2hax.enable)
		np2haxcore.hltflag = 0;
#endif
	carry_late_frames(target ? elapsed - target : 0);
	frames = 0;
	wait_for = 0;
	return NP2_HOST_OK;
}

int32_t np2_host_frame_delay_ms(void)
{
	const UINT delay = timing_delay_ms(wait_for);
	/* A normal PC-98 frame takes about 18 ms. Poll input during longer waits. */
	return (int32_t)(delay > 20U ? 16U : MAX(delay, 1U));
}

int32_t np2_sdl_advance(void) {
	const UINT skip = np2oscfg.DRAW_SKIP;
	const BOOL fast = inputmng_fast_forward();
	/* When a timer expires, use this callback for the next frame. */
	if(!fast && wait_for && finish_interval(wait_for) == NP2_HOST_WAIT) {
		return NP2_HOST_WAIT;
	}

	joymng_sync();
	if (!taskmng_isavail())
		return NP2_HOST_ERROR;
#if defined(SUPPORT_ASYNC_CPU)
	pccore_asynccpustat.drawskip = skip ? skip : 1;
	pccore_asynccpustat.nowait = fast;
	/* Measure one guest frame, excluding the host's wait between frames. */
	const BOOL measure = np2cfg.asynccpu && !fast;
	const UINT32 start = measure ? timing_getcount_raw() : 0;
#endif
	/* Let the core finish sound_sync() before the renderer can block. */
	scrnmng_defer_present();
	np2_session_frame(skip ? draw_phase == 0 : frames == 0);
	scrnmng_flush_present();
#if defined(SUPPORT_ASYNC_CPU)
	if(measure && !np2cfg.asynccpu) {
		/* The guest can turn off adjustment through the system port. */
		pccore_set_multiplier(pccore.maxmultiple);
	} else if(measure) {
		pccore_asynccpustat.lastTimingValue = timing_getcount_raw() - start;
	}
#endif
	if(skip) {
		/* Skip only the draw. Each guest frame supplies the next batch of audio. */
		if(++draw_phase >= skip) {
			draw_phase = 0;
		}
		if(fast) {
			return draw_phase ? NP2_HOST_OK : finish_interval(0);
		}
		wait_for = 1;
		return finish_interval(wait_for);
	}
	if(fast) {
		if(timing_getcount()) {
			return finish_interval(0);
		}
		frames = 1;
	} else {
		frames++;
		UINT elapsed = timing_getcount();
		if (frames > elapsed) {
			wait_for = frames;
			if (frame_limit > 1)
				frame_limit--;
			return NP2_HOST_WAIT;
		}
		if (frames >= frame_limit) {
			if (frame_limit < MAX_FRAME_SKIP)
				frame_limit++;
			carry_late_frames(elapsed - frames);
			frames = 0;
		}
	}
	return NP2_HOST_OK;
}
