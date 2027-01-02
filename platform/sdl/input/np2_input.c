// SPDX-License-Identifier: MIT
#include "np2_input.h"

void np2_keyboard_event(NP2Keyboard *keyboard, const SDL_KeyboardEvent *event, uint8_t code,
                        NP2KeySink send) {
	unsigned key = event->scancode;
	if (key == SDL_SCANCODE_UNKNOWN || key >= SDL_SCANCODE_COUNT || event->repeat)
		return;

	if (event->down) {
		if (keyboard->held[key] || code >= SDL_arraysize(keyboard->references))
			return;
		keyboard->held[key] = code + 1;
		if (keyboard->references[code]++ == 0)
			send(code, true);
	} else if (keyboard->held[key]) {
		code = keyboard->held[key] - 1;
		keyboard->held[key] = 0;
		if (--keyboard->references[code] == 0)
			send(code, false);
	}
}

void np2_keyboard_release(NP2Keyboard *keyboard, NP2KeySink send) {
	for (unsigned code = 0; code < SDL_arraysize(keyboard->references); ++code) {
		if (keyboard->references[code])
			send((uint8_t)code, false);
	}
	SDL_zero(*keyboard);
}

void np2_mouse_event(NP2Mouse* mouse, const SDL_Event* event, double speed)
{
	switch (event->type) {
	case SDL_EVENT_MOUSE_MOTION:
		mouse->x += event->motion.xrel * speed;
		mouse->y += event->motion.yrel * speed;
		break;
	case SDL_EVENT_MOUSE_BUTTON_DOWN:
	case SDL_EVENT_MOUSE_BUTTON_UP:
		if (event->button.button == SDL_BUTTON_LEFT || event->button.button == SDL_BUTTON_RIGHT) {
			SDL_MouseButtonFlags mask = SDL_BUTTON_MASK(event->button.button);
			if (event->button.down)
				mouse->buttons |= mask;
			else
				mouse->buttons &= ~mask;
		}
		break;
	}
}

SDL_MouseButtonFlags np2_mouse_read(NP2Mouse *mouse, int16_t *x, int16_t *y, bool consume) {
	/* Keep subpixel motion and any delta too large for one guest read. */
	*x = (int16_t)SDL_clamp(mouse->x, INT16_MIN, INT16_MAX);
	*y = (int16_t)SDL_clamp(mouse->y, INT16_MIN, INT16_MAX);
	if (consume) {
		mouse->x -= *x;
		mouse->y -= *y;
	}
	return mouse->buttons;
}
