/*
 * Copyright (c) 2001-2003, 2015 NONAKA Kimihiro
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
 * IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
 * OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 * IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
 * NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
 * THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include <soundmng.h>

#if defined(_MSC_VER)
#define strcasecmp _stricmp
#define strncasecmp _strnicmp
#endif

UINT8
snddrv_drv2num(const char* cfgstr)
{

	if (strcasecmp(cfgstr, "SDL") == 0 || strcasecmp(cfgstr, "SDL3") == 0)
		return SNDDRV_SDL;
	return SNDDRV_NODRV;
}

const char *
snddrv_num2drv(UINT8 num)
{

	switch (num) {
	case SNDDRV_SDL:
		return "SDL";
	}
	return "nosound";
}

#if !defined(NOSOUND)

#include <np2.h>
#if defined(VERMOUTH_LIB)
#include "audio/vermouth/vermouth.h"

MIDIMOD vermouth_module = NULL;
#endif

BRESULT soundmng_initialize(void) {
	np2_audio_init();
	np2_audio_select(np2oscfg.sound_device);
	return SUCCESS;
}

void soundmng_deinitialize(void) { np2_audio_quit(); }

UINT soundmng_create(UINT rate, UINT ms) {
	if (np2oscfg.snddrv == SNDDRV_NODRV)
		return 0;
	UINT frames = np2_audio_open(rate, ms);
	if (!frames)
		return 0;
#if defined(VERMOUTH_LIB)
	vermouth_module = midimod_create(rate);
	if (vermouth_module)
		midimod_loadall(vermouth_module);
#endif
	return frames;
}

void soundmng_destroy(void) {
	np2_audio_close();
#if defined(VERMOUTH_LIB)
	if (vermouth_module)
		midimod_destroy(vermouth_module);
	vermouth_module = NULL;
#endif
}
#endif
