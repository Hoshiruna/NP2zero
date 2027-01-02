// SPDX-License-Identifier: BSD-3-Clause
#include "np2interop.h"

#ifdef USE_MAME_BSD

	#include "np2compatible.h"
	#include <cpucore.h>
	#include <pccore.h>
	#include <audio/sound.h>
	#include <ymfm/ymfm_c.h>

	#include <limits.h>
	#include <stdlib.h>
	#include <string.h>

	// The NP2 save format appends this packed record to YMFM's chip state.
	// Keep the field order and the original one-byte timer flags.
	#pragma pack(push, 1)
typedef struct
{
	int32_t clock;
	int32_t fmrate;
	int32_t playrate;
	double remainder;
	int16_t last_sample[4];
	uint8_t address;
	uint8_t timer_value[2];
	uint8_t timer_control;
	uint8_t running[2];
	uint8_t overflow[2];
	uint32_t started[2];
	uint8_t reserved[128];
} Opl3State;
	#pragma pack(pop)

_Static_assert(sizeof(Opl3State) == 172, "OPL3 save record size changed");

typedef struct
{
	ymfm_opl3* chip;
	Opl3State state;
} Opl3;

void* YMF262Init(int clock, int rate)
{
	Opl3* opl = calloc(1, sizeof(*opl));
	if(!opl) {
		return NULL;
	}

	opl->chip = ymfm_opl3_create();
	if(!opl->chip) {
		free(opl);
		return NULL;
	}
	opl->state.clock = clock;
	opl->state.fmrate = ymfm_opl3_sample_rate(opl->chip, clock);
	YMF262ResetChip(opl, rate);
	return opl;
}

void YMF262Shutdown(void* handle)
{
	Opl3* opl = handle;
	if(opl) {
		ymfm_opl3_destroy(opl->chip);
		free(opl);
	}
}

void YMF262ResetChip(void* handle, int rate)
{
	Opl3* opl = handle;
	if(!opl) {
		return;
	}

	ymfm_opl3_reset(opl->chip);
	Opl3State* s = &opl->state;
	s->playrate = rate;
	s->address = 0;
	s->timer_control = 0;
	for(int i = 0; i < 2; ++i) {
		s->timer_value[i] = 0;
		s->running[i] = 0;
		s->overflow[i] = 0;
		s->started[i] = 0;
	}
}

static uint32_t cpu_ticks(void)
{
	return CPU_CLOCK + CPU_BASECLOCK - CPU_REMCLOCK;
}

static void set_timer_control(Opl3State* s, uint8_t value)
{
	for(int i = 0; i < 2; ++i) {
		const unsigned bit = 1u << i;
		if(value & 0x80) {
			s->running[i] = 0;
			s->overflow[i] = 0;
		} else if((value ^ s->timer_control) & bit) {
			s->running[i] = (value & bit) != 0;
			s->overflow[i] = 0;
			if(s->running[i]) {
				s->started[i] = cpu_ticks();
			}
		}
	}
	s->timer_control = value & 0x7f;
}

int YMF262Write(void* handle, int port, int value)
{
	Opl3* opl = handle;
	if(!opl) {
		return 0;
	}

	ymfm_opl3_write(opl->chip, port, (uint8_t)value);
	Opl3State* s = &opl->state;
	if(port == 0) {
		s->address = (uint8_t)value;
	} else if(port == 1) {
		switch(s->address) {
			case 2:
			case 3:
				s->timer_value[s->address - 2] = (uint8_t)value;
				break;
			case 4:
				set_timer_control(s, (uint8_t)value);
				break;
		}
	}
	return ymfm_opl3_read_status(opl->chip) >> 7;
}

UINT8 YMF262Read(void* handle, int port)
{
	Opl3* opl = handle;
	if(!opl) {
		return 0;
	}

	// Timer status is latched on reads. Periods are 80.8 and 323.1 microseconds.
	static const uint32_t period_tenths_us[2] = { 808, 3231 };
	Opl3State* s = &opl->state;
	uint8_t status = 0;
	for(int i = 0; i < 2; ++i) {
		const uint8_t mask = 0x40 >> i;
		if(!s->running[i] || (s->timer_control & mask)) {
			continue;
		}

		const uint32_t ticks = pccore.realclock / 1000 * (256 - s->timer_value[i]) * period_tenths_us[i] / 10000;
		if(cpu_ticks() - s->started[i] >= ticks) {
			s->overflow[i] = 1;
		}
		if(s->overflow[i]) {
			status |= 0x80 | mask;
		}
	}
	return (ymfm_opl3_read(opl->chip, port) & 0x1f) | status;
}

int YMF262FlagSave(void* handle, void* dst)
{
	Opl3* opl = handle;
	if(!opl) {
		return 0;
	}

	const uint8_t* bytes;
	size_t size = ymfm_opl3_save(opl->chip, &bytes);
	if(!size || size > INT_MAX - sizeof(opl->state)) {
		return 0;
	}
	if(dst) {
		memcpy(dst, bytes, size);
		memcpy((uint8_t*)dst + size, &opl->state, sizeof(opl->state));
	}
	return (int)(size + sizeof(opl->state));
}

int YMF262FlagLoad(void* handle, void* src, int size)
{
	Opl3* opl = handle;
	if(!opl || !src || size <= 0) {
		return 0;
	}

	const int current_size = YMF262FlagSave(opl, NULL);
	if(!current_size) {
		return 0;
	}
	if(size != current_size) {
		ymfm_opl3_reset(opl->chip);
		const int restored = YMF262FlagLoad_NP2REV97(opl->chip, src, size);
		// Older NP2 builds also accept unknown blocks with the chip reset.
		return restored ? restored : current_size;
	}

	const size_t chip_size = size - sizeof(opl->state);
	Opl3State saved;
	memcpy(&saved, (const uint8_t*)src + chip_size, sizeof(saved));
	if(saved.fmrate <= 0 || !(saved.remainder >= 0.0 && saved.remainder < 1.0)) {
		return 0;
	}
	if(!ymfm_opl3_restore(opl->chip, src, chip_size)) {
		return 0;
	}
	opl->state = saved;
	opl->state.playrate = soundcfg.rate;
	return current_size;
}

void YMF262UpdateOne(void* handle, INT16** buffers, int length)
{
	Opl3* opl = handle;
	if(!opl || !buffers || length <= 0) {
		return;
	}

	Opl3State* s = &opl->state;
	const double frames = s->playrate > 0 ? s->remainder + (double)length * s->fmrate / s->playrate : 0;
	if(frames > INT_MAX) {
		return;
	}
	const int count = (int)frames;
	s->remainder = frames - count;

	if(count <= 0) {
		for(int ch = 0; ch < 4; ++ch) {
			for(int i = 0; i < length; ++i) {
				buffers[ch][i] = s->last_sample[ch] / 2;
			}
		}
		return;
	}
	if(!ymfm_opl3_generate(opl->chip, count)) {
		for(int ch = 0; ch < 4; ++ch) {
			memset(buffers[ch], 0, sizeof(INT16) * length);
		}
		return;
	}

	// When upsampling, the last output position may round past this block.
	for(int i = 0; i < length; ++i) {
		int index = (int)((double)i * s->fmrate / s->playrate);
		const int32_t* frame = ymfm_opl3_frame(opl->chip, index < count ? index : count - 1);
		for(int ch = 0; ch < 4; ++ch) {
			buffers[ch][i] = (INT16)(frame[ch] / 2);
		}
	}
	const int32_t* last = ymfm_opl3_frame(opl->chip, count - 1);
	for(int ch = 0; ch < 4; ++ch) {
		s->last_sample[ch] = (int16_t)last[ch];
	}
}

#endif
