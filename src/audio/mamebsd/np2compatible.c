/* Import NP2 Rev.97 OPL3 states into YMFM. See LICENSES/mamebsd. */
#include <compiler.h>

#ifdef USE_MAME_BSD

	#include "np2compatible.h"
	#include <common/common.h>

/* Rev.97 saved native structs. The file size identifies the writer's
 * pointer width, independently of the host loading the state. */
typedef struct
{
	int size, channel_stride, slot_stride;
	int address, nts, four_op, exreg, dam, dvb, rhythm, sr7;
	int mult, ksr, egt, vib, am, ksl, tl, ar, dr, sl, rr, ws;
} Rev97Layout;

static const Rev97Layout layout32 = {
	.size = 14032,
	.channel_stride = 512,
	.slot_stride = 128,
	.address = 13736,
	.nts = 13742,
	.four_op = 269,
	.exreg = 13720,
	.dam = 13688,
	.dvb = 13689,
	.rhythm = 13721,
	.sr7 = 9504,
	.mult = 15,
	.ksr = 12,
	.egt = 41,
	.vib = 92,
	.am = 88,
	.ksl = 13,
	.tl = 44,
	.ar = 0,
	.dr = 4,
	.sl = 56,
	.rr = 8,
	.ws = 93,
};

static const Rev97Layout layout64 = {
	.size = 14344,
	.channel_stride = 528,
	.slot_stride = 136,
	.address = 14024,
	.nts = 14030,
	.four_op = 285,
	.exreg = 14008,
	.dam = 13976,
	.dvb = 13977,
	.rhythm = 14009,
	.sr7 = 9792,
	.mult = 15,
	.ksr = 12,
	.egt = 49,
	.vib = 100,
	.am = 96,
	.ksl = 13,
	.tl = 52,
	.ar = 0,
	.dr = 4,
	.sl = 64,
	.rr = 8,
	.ws = 101,
};

static void select_register(ymfm_opl3* chip, uint32_t address)
{
	ymfm_opl3_write(chip, (address & 0x100) ? 2 : 0, (uint8_t)address);
}

static void write_register(ymfm_opl3* chip, uint32_t address, uint8_t value)
{
	select_register(chip, address);
	ymfm_opl3_write(chip, 1, value);
}

static uint8_t slot_register(const Rev97Layout* layout, const uint8_t* slot, uint8_t group)
{
	switch(group) {
		case 0x20:
			return (uint8_t)((slot[layout->mult] / 2) | (slot[layout->ksr] ? 0 : 0x10) |
				slot[layout->egt] | slot[layout->vib] | (LOADINTELDWORD(slot + layout->am) ? 0x80 : 0));
		case 0x40: {
			const uint8_t ksl = slot[layout->ksl];
			const uint32_t tl = LOADINTELDWORD(slot + layout->tl);
			return (uint8_t)((ksl != 31 ? ksl << 6 : 0) | (tl >> 2));
		}
		case 0x60: {
			const uint32_t ar = LOADINTELDWORD(slot + layout->ar);
			const uint32_t dr = LOADINTELDWORD(slot + layout->dr);
			return (uint8_t)((ar ? ((ar - 16) << 2) & 0xf0 : 0) | (dr ? ((dr - 16) >> 2) & 0x0f : 0));
		}
		case 0x80: {
			const uint32_t sl = LOADINTELDWORD(slot + layout->sl);
			const uint32_t rr = LOADINTELDWORD(slot + layout->rr);
			return (uint8_t)((sl & 0xf0) | (rr ? ((rr - 16) >> 2) & 0x0f : 0));
		}
		case 0xe0:
			return slot[layout->ws];
	}
	return 0;
}

int YMF262FlagLoad_NP2REV97(ymfm_opl3* chip, const void* srcbuf, int size)
{
	const uint8_t* state = srcbuf;
	const Rev97Layout* layout;
	if(size == layout32.size) {
		layout = &layout32;
	} else if(size == layout64.size) {
		layout = &layout64;
	} else {
		return 0;
	}

	/* Enable the expansion bank before writing any other high registers. */
	write_register(chip, 0x105, state[layout->exreg] ? 1 : 0);
	static const int paired_channels[] = { 0, 1, 2, 9, 10, 11 };
	uint8_t four_op = 0;
	for(size_t i = 0; i < NELEMENTS(paired_channels); ++i) {
		if(state[layout->channel_stride * paired_channels[i] + layout->four_op]) {
			four_op |= (uint8_t)(1U << i);
		}
	}
	write_register(chip, 0x104, four_op);
	write_register(chip, 0x08, state[layout->nts]);
	write_register(chip, 0xbd, (uint8_t)(state[layout->dam] | (state[layout->dvb] << 3) | state[layout->rhythm]));

	for(int i = 0; i < 9; ++i) {
		const uint8_t* sr7 = state + layout->sr7 + sizeof(uint32_t) * i;
		write_register(chip, 0xc0 + i, (uint8_t)LOADINTELDWORD(sr7));
		write_register(chip, 0x1c0 + i, (uint8_t)LOADINTELDWORD(sr7 + 9 * sizeof(uint32_t)));
	}

	/* Each bank has three blocks of six operators. Replay each register
	 * group in the original order, alternating banks for each operator. */
	static const uint8_t groups[] = { 0x20, 0x40, 0x60, 0x80, 0xe0 };
	for(size_t g = 0; g < NELEMENTS(groups); ++g) {
		for(int op = 0; op < 18; ++op) {
			const int block = op / 6;
			const int index = block * 8 + op % 6;
			const int slot_index = (op % 6) / 3;
			for(int bank = 0; bank < 2; ++bank) {
				const int channel = bank * 9 + block * 3 + op % 3;
				const uint8_t* slot = state + channel * layout->channel_stride + slot_index * layout->slot_stride;
				write_register(chip, bank * 0x100 + groups[g] + index, slot_register(layout, slot, groups[g]));
			}
		}
	}
	select_register(chip, LOADINTELDWORD(state + layout->address));
	return size;
}

#endif
