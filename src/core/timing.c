#include	<compiler.h>
#include	<pccore.h>
#include	<storage/fdd/diskdrv.h>
#include	<storage/fdd/fdd_mtr.h>
#include	<timing.h>


typedef struct {
	UINT32	tick;
	UINT32	msstep;
	UINT	cnt;
	UINT32	fraction;
} TIMING;

static	TIMING	timing;

/* One millisecond at normal speed is 128 units. Keep those extra bits
	until a whole frame is consumed, even when the host polls every millisecond. */
enum
{
	SPEED_SHIFT = 7,
	FRAME_SHIFT = TIMING_MSSHIFT + SPEED_SHIFT
};
static UINT32 timing_speed = 1U << SPEED_SHIFT;

void timing_reset(void) {

	timing.tick = GETTICK();
	timing.cnt = 0;
	timing.fraction = 0;
}

void timing_setrate(UINT lines, UINT crthz) {

	timing.msstep = (crthz << (TIMING_MSSHIFT - 3)) / lines / (1000 >> 3);
}

void timing_setcount(UINT value) {

	timing.cnt = value;
}

void timing_setspeed(UINT32 value)
{
	timing_speed = value;
}

UINT32 timing_getmsstep(void)
{
	return(timing.msstep);
}

static UINT64 elapsed_frames(UINT32 now)
{
	UINT64 units = (UINT64)(now - timing.tick) * timing_speed;
	/* Limit catch-up to one second of guest time. */
	units = MIN(units, 1000U << SPEED_SHIFT);
	return timing.fraction + units * timing.msstep;
}

/* GETTICK advances in whole milliseconds. Waking before the next eligible
	tick costs another trip through the UI queue without advancing the guest. */
UINT timing_delay_ms(UINT target)
{
	const UINT64 step = (UINT64)timing_speed * timing.msstep;
	if(!step || timing.cnt >= target) {
		return 0;
	}
	const UINT64 remaining = (UINT64)(target - timing.cnt) << FRAME_SHIFT;
	const UINT64 elapsed = elapsed_frames(GETTICK());
	return elapsed < remaining ? (UINT)((remaining - elapsed + step - 1) / step) : 0;
}

UINT timing_getcount(void)
{
	UINT32 now = GETTICK();
	if(now != timing.tick) {
		UINT64 elapsed = elapsed_frames(now);
		timing.tick = now;
		fddmtr_callback(now);
		timing.cnt += (UINT)(elapsed >> FRAME_SHIFT);
		timing.fraction = (UINT32)(elapsed & ((1U << FRAME_SHIFT) - 1));
	}
	return timing.cnt;
}

UINT timing_getcount_baseclock(void)
{
	UINT32 now = GETTICK();
	if(now == timing.tick) {
		return 0;
	}
	return timing.cnt + (UINT)(elapsed_frames(now) >> FRAME_SHIFT);
}

UINT32 timing_getcount_raw(void)
{
	return (timing.cnt << TIMING_MSSHIFT) + (UINT32)(elapsed_frames(GETTICK()) >> SPEED_SHIFT);
}
