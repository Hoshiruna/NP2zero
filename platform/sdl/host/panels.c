// SPDX-License-Identifier: MIT
#include <compiler.h>

#if defined(NP2_HOST_SHARED)
	#include "host_internal.h"
	#include "sysmng.h"
	#include <common/generic/keydisp.h>
	#include <common/generic/memdbg32.h>
	#include <common/generic/softkbd.h>

static int monitor;
static uint32_t activity;

static UINT32 note_color(CMNPALFN* palette, UINT index)
{
	(void)palette;
	static const UINT32 colors[] = { 0xff16191c, 0xfff5f5f5, 0xffdc3535 };
	return colors[index];
}

static void panel_palette(CMNPAL* dest, const RGB32* source, UINT count, UINT bpp)
{
	(void)bpp;
	for(UINT i = 0; i < count; ++i) {
		dest[i].pal32.d = source[i].d | 0xff000000;
	}
}

void np2_sdl_panels_init(void)
{
	activity = 0;
	monitor = NP2_PANEL_OFF;
	softkbd_initialize();
	#if defined(CPUCORE_IA32) && defined(SUPPORT_MEMDBG32)
	memdbg32_initialize();
	#endif
	keydisp_initialize();
	CMNPALFN palette = { 0 };
	palette.get32 = note_color;
	keydisp_setpal(&palette);
}

void np2_sdl_panels_quit(void)
{
	keydisp_setmode(KEYDISP_MODENONE);
	keydisp_reset();
	softkbd_deinitialize();
}

void np2_sdl_release_key(void)
{
	softkbd_up();
}

int32_t np2_sdl_soft_key(int32_t x, int32_t y)
{
	if(x < 0) {
		softkbd_up();
		return NP2_HOST_OK;
	}
	int width, height;
	if(softkbd_getsize(&width, &height) != SUCCESS || x >= width || y < 0 || y >= height) {
		return NP2_HOST_ERROR;
	}
	softkbd_down(x, y);
	return NP2_HOST_OK;
}

int32_t np2_sdl_draw_panel(int32_t kind, uint8_t* pixels, int32_t capacity, int32_t* width, int32_t* height, int paused)
{
	*width = *height = 0;
	bool keyboard = kind == NP2_PANEL_KEYBOARD;
	if(keyboard) {
		if(softkbd_getsize(width, height) != SUCCESS) {
			return NP2_HOST_ERROR;
		}
		if(!pixels) {
			return softkbd_process() ? NP2_HOST_OK : NP2_HOST_WAIT;
		}
	} else if(kind == NP2_PANEL_MEMORY) {
	#if defined(CPUCORE_IA32) && defined(SUPPORT_MEMDBG32)
		memdbg32_getsize(width, height);
		if(!pixels) {
			return NP2_HOST_OK;
		}
	#else
		return NP2_HOST_ERROR;
	#endif
	} else {
		if(monitor != kind) {
			monitor = kind;
			keydisp_setmode((UINT8)kind);
		}
		if(kind == NP2_PANEL_OFF) {
			return NP2_HOST_OK;
		}
		/* The desktop polls at 30 Hz. Advance note fades once per query. */
		UINT8 flags = pixels ? 0 : keydisp_process(paused ? 0 : 2);
		keydisp_getsize(width, height);
		if(!pixels) {
			return flags && *height > 1 ? NP2_HOST_OK : NP2_HOST_WAIT;
		}
	}
	if(*width <= 0 || *width > 1024 || *height <= 0 || *height > 1024 || capacity < *width * *height * 4) {
		return NP2_HOST_ERROR;
	}
	CMNVRAM frame = { pixels, *width, *height, 4, *width * 4, 32 };
	if(keyboard) {
		softkbd_paint(&frame, panel_palette, TRUE);
	#if defined(CPUCORE_IA32) && defined(SUPPORT_MEMDBG32)
	} else if(kind == NP2_PANEL_MEMORY) {
		if(!memdbg32_paint(&frame, panel_palette, TRUE)) {
			return NP2_HOST_ERROR;
		}
	#endif
	} else if(*height > 1) {
		keydisp_paint(&frame, TRUE);
	} else {
		/* No sound board is bound. Only the top border remains. */
		ZeroMemory(pixels, frame.yalign);
	}
	return NP2_HOST_OK;
}

void sysmng_fddaccess(UINT drive)
{
	if(drive < 4) {
		activity |= 1u << drive;
	}
}

void sysmng_hddaccess(UINT drive)
{
	(void)drive;
	activity |= 1u << 4;
}

uint32_t np2_sdl_take_activity(void)
{
	uint32_t bits = activity;
	activity = 0;
	return bits;
}
#endif
