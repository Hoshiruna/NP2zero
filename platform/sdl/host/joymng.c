/*-
 * Copyright (C) 2004 NONAKA Kimihiro <nonakap@gmail.com>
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

#include <compiler.h>
#include "np2.h"
#include "joymng.h"
#include "host_internal.h"
#include <input/gamepad.h>

static NP2Pad *pad;
static NP2PadState sample;
static BOOL initialized;
static BOOL suspended;
static UINT8 status = 0xff;

static void clear_sample(void) {
	SDL_zero(sample);
	status = 0xff;
}

void joymng_deinitialize(void) {
	clear_sample();
	np2_pad_close(pad);
	pad = NULL;
	if (initialized)
		SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
	initialized = FALSE;
}

static void pad_error(const char *reason) {
	char message[1024];
	SDL_strlcpy(message, reason, sizeof(message));
	joymng_deinitialize();
	np2_sdl_report_error("SDL3 joystick", message);
}

void joymng_initialize(void) {
	joymng_deinitialize();
	if (!np2oscfg.JOYPAD1)
		return;
	initialized = SDL_InitSubSystem(SDL_INIT_GAMEPAD);
	if (initialized)
		pad = np2_pad_open(np2oscfg.JOYDEV[0]);
	if (!pad)
		pad_error(SDL_GetError());
}

int joymng_enumerate(void (*visit)(const char *index, const char *name)) {
	if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD))
		return -1;
	int count;
	SDL_JoystickID *ids = SDL_GetJoysticks(&count);
	const BOOL failed = ids == NULL;
	char error[1024];
	if (!ids)
		SDL_strlcpy(error, SDL_GetError(), sizeof(error));
	for (int i = 0; ids && i < count; ++i) {
		char index[16];
		SDL_snprintf(index, sizeof(index), "%d", i);
		const char *name = SDL_GetJoystickNameForID(ids[i]);
		visit(index, name ? name : "Unnamed joystick");
	}
	SDL_free(ids);
	SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
	if (failed) {
		SDL_SetError("%s", error);
		return -1;
	}
	return count;
}

static void print_joystick(const char *index, const char *name) { printf("%s\t%s\n", index, name); }

int joymng_list(void) {
	int count = joymng_enumerate(print_joystick);
	if (count < 0) {
		fprintf(stderr, "%s\n", SDL_GetError());
		return FAILURE;
	}
	if (!count)
		puts("No joysticks connected.");
	return SUCCESS;
}

void joymng_removed(SDL_JoystickID id) {
	if (pad && np2_pad_id(pad) == id)
		pad_error("The selected joystick was disconnected.");
}

void joymng_suspend(BOOL value) {
	suspended = value;
	clear_sample();
}

/* Sample once per frame. Guest port reads must see the same buttons and axes. */
void joymng_sync(void) {
	if (!pad || suspended)
		return;
	if (!np2_pad_read(pad, np2oscfg.JOYAXISMAP[0], np2oscfg.JOYBTNMAP[0], &sample)) {
		pad_error(SDL_GetError());
		return;
	}
	status = 0xff;
	if (sample.axis[0] > 0x4000)
		status &= ~JOY_RIGHT_BIT;
	else if (sample.axis[0] < -0x4000)
		status &= ~JOY_LEFT_BIT;
	if (sample.axis[1] > 0x4000)
		status &= ~JOY_DOWN_BIT;
	else if (sample.axis[1] < -0x4000)
		status &= ~JOY_UP_BIT;

	for (int i = 0; i < JOY_NBUTTON; ++i) {
		if (sample.button[i]) {
			UINT8 mapping = np2oscfg.JOY1BTN[i];
			status &= ~((mapping & 3) << ((mapping & 4) ? 4 : 6));
		}
	}
}

REG8 joymng_getstat(void) { return status; }
REG8 joymng_available(void) { return pad != NULL; }
UINT32 joymng_getAnalogX(void) { return (UINT32)(sample.axis[0] + 32768); }
UINT32 joymng_getAnalogY(void) { return (UINT32)(sample.axis[1] + 32768); }
