#include <compiler.h>
#include "mousemng.h"
#include "np2.h"
#include <input/np2_input.h>

static NP2Mouse mouse;

void mousemng_reset(void) { SDL_zero(mouse); }

void mousemng_event(const SDL_Event* event)
{
	np2_mouse_event(&mouse, event, (double)np2oscfg.mousemul / np2oscfg.mousediv);
}

UINT8 mousemng_getstat(SINT16 *x, SINT16 *y, int clear) {
	SDL_MouseButtonFlags buttons = np2_mouse_read(&mouse, x, y, clear != 0);
	/* The PC-98 mouse interface uses active-low button signals. */
	return ((buttons & SDL_BUTTON_LMASK) ? 0 : 0x80) | ((buttons & SDL_BUTTON_RMASK) ? 0 : 0x20);
}
