#if !defined(__APPLE__)
#define _POSIX_C_SOURCE 199309L
#endif
#include	<compiler.h>
#include	"inputmng.h"
#include	"taskmng.h"
#include "scrnmng.h"
#include <runtime/np2_tickcount.h>

BOOL task_avail;

void sighandler(int signo) {

	(void)signo;
	task_avail = FALSE;
}


void taskmng_initialize(void) {

	task_avail = TRUE;
}

void taskmng_exit(void) {

	task_avail = FALSE;
}

void taskmng_rol(void) {
	SDL_Event event;
	inputmng_sync_focus();
	while (task_avail && SDL_PollEvent(&event)) {
		switch (event.type) {
			case SDL_EVENT_RENDER_TARGETS_RESET:
			case SDL_EVENT_WINDOW_EXPOSED:
			case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
				scrnmng_update();
				break;
			case SDL_EVENT_RENDER_DEVICE_LOST:
				scrnmng_device_lost();
				break;
			case SDL_EVENT_RENDER_DEVICE_RESET:
				scrnmng_reset_texture();
				break;
			case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
			case SDL_EVENT_QUIT:
				taskmng_exit();
				break;
			default:
				inputmng_event(&event);
				break;
		}
	}
}

BOOL taskmng_sleep(UINT32 tick) {
	const uint64_t start = NP2_TickCount_Milliseconds();
	while (task_avail && NP2_TickCount_Milliseconds() - start < tick) {
		taskmng_rol();
		if (task_avail && NP2_TickCount_Milliseconds() - start < tick)
			NP2_Sleep_ms(1);
	}
	return task_avail;
}
