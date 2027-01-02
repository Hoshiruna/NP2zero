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

#if defined(NP2_HOST_SHARED)
void taskmng_request_exit(void)
{
	/* Route guest poweroff through the desktop's cancellable close path. */
	SDL_Event quit = { 0 };
	quit.type = SDL_EVENT_QUIT;
	inputmng_event(&quit);
}
#endif

void taskmng_rol(void) {
	SDL_Event event;
	BOOL repaint = FALSE;
	inputmng_sync_focus();
	while (task_avail && SDL_PollEvent(&event)) {
		switch (event.type) {
			case SDL_EVENT_RENDER_TARGETS_RESET:
				scrnmng_update();
				repaint = FALSE;
				break;
			case SDL_EVENT_WINDOW_EXPOSED:
			case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
			case SDL_EVENT_WINDOW_RESTORED:
				repaint = TRUE;
				break;
			case SDL_EVENT_RENDER_DEVICE_LOST:
				scrnmng_device_lost();
				break;
			case SDL_EVENT_RENDER_DEVICE_RESET:
				scrnmng_reset_texture();
				repaint = FALSE;
				break;
			case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
			case SDL_EVENT_QUIT:
#if defined(NP2_HOST_SHARED)
				/* The desktop can cancel close while finishing a print job or saving the session. */
				inputmng_event(&event);
#else
				taskmng_exit();
#endif
				break;
			default:
				inputmng_event(&event);
				break;
		}
	}
	if(task_avail && repaint) {
		scrnmng_repaint();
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
