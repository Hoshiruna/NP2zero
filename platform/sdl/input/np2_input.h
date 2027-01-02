// SPDX-License-Identifier: MIT
#pragma once

#include <SDL3/SDL_events.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Remember the guest key selected at key-down, including aliases such as
 * Return and keypad Enter. Zero in held[] means the physical key is up. */
typedef struct {
	uint8_t held[SDL_SCANCODE_COUNT];
	/* User mappings start at 0x90. Reserve 0xff for unmapped keys. */
	uint16_t references[UINT8_MAX];
} NP2Keyboard;

typedef void (*NP2KeySink)(uint8_t code, bool down);

void np2_keyboard_event(NP2Keyboard *keyboard, const SDL_KeyboardEvent *event, uint8_t code,
                        NP2KeySink send);
void np2_keyboard_release(NP2Keyboard *keyboard, NP2KeySink send);

typedef struct {
	double x, y;
	SDL_MouseButtonFlags buttons;
} NP2Mouse;

void np2_mouse_event(NP2Mouse* mouse, const SDL_Event* event, double speed);
SDL_MouseButtonFlags np2_mouse_read(NP2Mouse *mouse, int16_t *x, int16_t *y, bool consume);

#ifdef __cplusplus
}
#endif
