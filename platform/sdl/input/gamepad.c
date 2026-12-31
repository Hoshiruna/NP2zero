// SPDX-License-Identifier: MIT
#include "gamepad.h"
#include <SDL3/SDL_error.h>
#include <limits.h>

struct NP2Pad {
	SDL_JoystickID id;
	SDL_Gamepad *gamepad;
	SDL_Joystick *joystick;
	int axes;
	int buttons;
	bool hat;
};

static int device_index(const char *selection) {
	int value = 0;
	for (; *selection; ++selection) {
		int digit = *selection - '0';
		if (digit < 0 || digit > 9 || value > (INT_MAX - digit) / 10)
			return -1;
		value = value * 10 + digit;
	}
	return value;
}

NP2Pad *np2_pad_open(const char *selection) {
	int index = device_index(selection);
	if (index < 0) {
		SDL_SetError("Invalid joystick index: %s", selection);
		return NULL;
	}
	int count;
	SDL_JoystickID *ids = SDL_GetJoysticks(&count);
	if (!ids)
		return NULL;
	if (index >= count) {
		SDL_free(ids);
		SDL_SetError("Joystick %d is unavailable (%d connected).", index, count);
		return NULL;
	}
	SDL_JoystickID id = ids[index];
	SDL_free(ids);

	NP2Pad *pad = SDL_calloc(1, sizeof(*pad));
	if (!pad)
		return NULL;
	pad->id = id;
	if (!*selection && SDL_IsGamepad(id)) {
		pad->gamepad = SDL_OpenGamepad(id);
		if (pad->gamepad)
			pad->joystick = SDL_GetGamepadJoystick(pad->gamepad);
		pad->axes = SDL_GAMEPAD_AXIS_COUNT;
		pad->buttons = SDL_GAMEPAD_BUTTON_COUNT;
	} else {
		pad->joystick = SDL_OpenJoystick(id);
		if (pad->joystick) {
			pad->axes = SDL_GetNumJoystickAxes(pad->joystick);
			pad->buttons = SDL_GetNumJoystickButtons(pad->joystick);
			pad->hat = SDL_GetNumJoystickHats(pad->joystick) > 0;
		}
	}
	if (!pad->joystick || pad->axes < 0 || pad->buttons < 0) {
		np2_pad_close(pad);
		return NULL;
	}
	if ((pad->axes < 2 && !pad->hat) || pad->buttons < 2) {
		np2_pad_close(pad);
		SDL_SetError("Joystick %d requires two buttons and either two axes or a hat.", index);
		return NULL;
	}
	return pad;
}

SDL_JoystickID np2_pad_id(const NP2Pad *pad) { return pad->id; }

void np2_pad_close(NP2Pad *pad) {
	if (!pad)
		return;
	/* SDL owns the joystick returned by SDL_GetGamepadJoystick. */
	if (pad->gamepad)
		SDL_CloseGamepad(pad->gamepad);
	else if (pad->joystick)
		SDL_CloseJoystick(pad->joystick);
	SDL_free(pad);
}

static void apply_dpad(NP2PadState *state, bool left, bool right, bool up, bool down) {
	if (left != right)
		state->axis[0] = left ? INT16_MIN : INT16_MAX;
	if (up != down)
		state->axis[1] = up ? INT16_MIN : INT16_MAX;
}

bool np2_pad_read(NP2Pad *pad, const uint8_t axes[2], const uint8_t buttons[4],
                  NP2PadState *state) {
	SDL_zero(*state);
	if (!SDL_JoystickConnected(pad->joystick))
		return SDL_SetError("The selected joystick was disconnected.");

	SDL_Gamepad *gamepad = pad->gamepad;
	for (int i = 0; i < 2; ++i) {
		if (axes[i] == UINT8_MAX || axes[i] >= pad->axes)
			continue;
		state->axis[i] = gamepad ? SDL_GetGamepadAxis(gamepad, (SDL_GamepadAxis)axes[i])
		                         : SDL_GetJoystickAxis(pad->joystick, axes[i]);
	}
	for (int i = 0; i < 4; ++i) {
		if (buttons[i] == UINT8_MAX || buttons[i] >= pad->buttons)
			continue;
		state->button[i] = gamepad ? SDL_GetGamepadButton(gamepad, (SDL_GamepadButton)buttons[i])
		                           : SDL_GetJoystickButton(pad->joystick, buttons[i]);
	}
	if (gamepad) {
		apply_dpad(state, SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_LEFT),
		           SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT),
		           SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_UP),
		           SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_DOWN));
	} else if (pad->hat) {
		uint8_t hat = SDL_GetJoystickHat(pad->joystick, 0);
		apply_dpad(state, hat & SDL_HAT_LEFT, hat & SDL_HAT_RIGHT, hat & SDL_HAT_UP,
		           hat & SDL_HAT_DOWN);
	}
	/* A disabled axis must also ignore its digital direction buttons. */
	for (int i = 0; i < 2; ++i) {
		if (axes[i] == UINT8_MAX)
			state->axis[i] = 0;
	}
	return true;
}
