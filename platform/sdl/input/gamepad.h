// SPDX-License-Identifier: MIT
#pragma once

#include <SDL3/SDL_gamepad.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct NP2Pad NP2Pad;
typedef struct {
	int16_t axis[2];
	bool button[4];
} NP2PadState;

/* Caller owns SDL_INIT_GAMEPAD. Empty selection uses SDL gamepad mappings
 * when available. A numeric joystick index keeps legacy raw axis/button IDs. */
NP2Pad *np2_pad_open(const char *selection);
void np2_pad_close(NP2Pad *pad);
SDL_JoystickID np2_pad_id(const NP2Pad *pad);
bool np2_pad_read(NP2Pad *pad, const uint8_t axes[2], const uint8_t buttons[4], NP2PadState *state);

#ifdef __cplusplus
}
#endif
