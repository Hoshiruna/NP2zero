#include <compiler.h>
#include "host_internal.h"
#include "np2.h"
#include "joymng.h"
#include "taskmng.h"
#include <core/np2_session.h>
#include <pccore.h>
#include <timing.h>
#if defined(SUPPORT_IA32_HAXM)
#include <cpu/i386hax/haxcore.h>
#endif

enum { MAX_FRAME_SKIP = 12 };
static UINT frames;
static UINT wait_for;
static UINT frame_limit;

void np2_sdl_reset_pacing(void) {
	frames = 0;
	wait_for = 0;
	frame_limit = 1;
	timing_reset();
}

static int32_t finish_interval(UINT target) {
	if (timing_getcount() < target) {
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
	timing_setcount(0);
	frames = 0;
	wait_for = 0;
	return NP2_HOST_OK;
}

int32_t np2_sdl_advance(void) {
	const UINT skip = np2oscfg.DRAW_SKIP;
	const BOOL fast = np2oscfg.NOWAIT;
	/* When a timer expires, use this callback for the next frame. */
	if (!fast && (skip ? frames >= skip : wait_for != 0)) {
		if (finish_interval(skip ? skip : wait_for) == NP2_HOST_WAIT)
			return NP2_HOST_WAIT;
	}

	joymng_sync();
	if (!taskmng_isavail())
		return NP2_HOST_ERROR;
#if defined(SUPPORT_ASYNC_CPU)
	pccore_asynccpustat.drawskip = skip ? skip : 1;
	pccore_asynccpustat.nowait = fast;
#endif
	np2_session_frame(frames == 0);
	frames++;
	if (fast) {
		if (skip ? frames >= skip : timing_getcount() != 0)
			return finish_interval(0);
		if (!skip)
			frames = 1;
	} else if (!skip) {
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
			if (elapsed >= MAX_FRAME_SKIP)
				timing_reset();
			else
				timing_setcount(elapsed - frames);
			frames = 0;
		}
	}
	return NP2_HOST_OK;
}
