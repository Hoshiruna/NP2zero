#include <compiler.h>
#include "host_internal.h"
#include "np2.h"
#include "fontmng.h"
#include "inputmng.h"
#include "joymng.h"
#include "scrnmng.h"
#include "soundmng.h"
#include "sysmng.h"
#include "taskmng.h"
#include "sysmenu.h"
#include <core/np2_session.h>
#include <keystat.h>
#include <pccore.h>
#if defined(SUPPORT_WAB)
#include <video/wab/wab.h>
#endif
#if defined(SUPPORT_CL_GD5430)
#include <video/wab/cirrus_vga_extern.h>
#endif
#if defined(NP2_HOST_SHARED)
#include <SDL3/SDL_main.h>
#endif

static enum { HOST_CLOSED, HOST_RUNNING, HOST_PAUSED, HOST_STOPPED, HOST_FAILED } state;
static char last_error[4096];
static BOOL device_failed;

const char *np2_host_error(void) { return last_error; }

static int32_t fail(const char *reason) {
	SDL_strlcpy(last_error, reason && *reason ? reason : "Emulator startup failed.",
	            sizeof(last_error));
	return NP2_HOST_ERROR;
}

void np2_sdl_report_error(const char *device, const char *reason) {
	if (device_failed)
		return;
	if (!reason || !*reason)
		reason = "Device unavailable.";
	SDL_snprintf(last_error, sizeof(last_error), "%s: %s", device, reason);
#if defined(NP2_HOST_SHARED)
	device_failed = TRUE;
	taskmng_exit();
#else
	fprintf(stderr, "%s\n", last_error);
	SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, device, reason, scrnmng_window());
#endif
}

static void check_audio(void) {
#if !defined(NOSOUND)
	char error[3072];
	if (np2_audio_take_error(error, sizeof(error))) {
#if !defined(NP2_HOST_SHARED)
		soundrenewal = 1;
#endif
		np2_sdl_report_error("SDL3 audio", error);
	}
#endif
}

static void close_machine(void) {
	inputmng_deinit();
#if defined(SUPPORT_CL_GD5430)
	pc98_cirrus_vga_shutdown();
#endif
#if defined(SUPPORT_WAB)
	np2wab_shutdown();
#endif
	np2_session_close();
}

static void close_services(void) {
	soundmng_deinitialize();
	sysmng_deinitialize();
}

static void close_display(void) {
	scrnmng_destroy();
#if !defined(NP2_HOST_SHARED)
	sysmenu_destroy();
#endif
	fontmng_deinit();
	TRACETERM();
}

static int32_t prepare_query(NP2HostVisitor visit) {
	if (state != HOST_CLOSED && state != HOST_PAUSED)
		return fail("Pause the emulator before querying settings.");
	if (!visit)
		return fail("A settings visitor is required.");
	last_error[0] = '\0';
#if defined(NP2_HOST_SHARED)
	SDL_SetMainReady();
#endif
	return NP2_HOST_OK;
}

int32_t np2_host_read_settings(const char *config_utf8, NP2HostVisitor visit) {
	if (prepare_query(visit) != NP2_HOST_OK)
		return NP2_HOST_ERROR;
	if (state == HOST_PAUSED && config_utf8)
		return fail("Cannot change configuration files while paused.");
	if (state == HOST_CLOSED && !np2_sdl_load_config(config_utf8, NULL))
		return fail(SDL_GetError());
	np2_sdl_visit_settings(visit);
	return NP2_HOST_OK;
}

int32_t np2_host_list_devices(int32_t kind, NP2HostVisitor visit) {
	if (prepare_query(visit) != NP2_HOST_OK)
		return NP2_HOST_ERROR;
	if (kind == NP2_HOST_JOYSTICK)
		return joymng_enumerate(visit) >= 0 ? NP2_HOST_OK : fail(SDL_GetError());
#if !defined(NOSOUND)
	if (kind == NP2_HOST_PLAYBACK) {
		/* Balance our own subsystem reference. Never touch the running mixer. */
		if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
			return fail(SDL_GetError());
		int count = 0;
		SDL_AudioDeviceID *ids = SDL_GetAudioPlaybackDevices(&count);
		int32_t result = ids ? NP2_HOST_OK : fail(SDL_GetError());
		for (int i = 0; ids && i < count; ++i) {
			const char *name = SDL_GetAudioDeviceName(ids[i]);
			if (!name) {
				result = fail(SDL_GetError());
				break;
			}
			visit(name, name);
		}
		SDL_free(ids);
		SDL_QuitSubSystem(SDL_INIT_AUDIO);
		return result;
	}
#endif
	return fail("Unsupported device type.");
}

static UINT8 video_mode(int fullscreen, int rotation) {
	UINT8 mode = fullscreen ? SCRNMODE_FULLSCREEN : 0;
	if (rotation == 1)
		mode |= SCRNMODE_ROTATELEFT;
	else if (rotation == 2)
		mode |= SCRNMODE_ROTATERIGHT;
	return mode;
}

static int32_t start_machine(const char *config, int argc, char **argv, void *child) {
	if (state != HOST_CLOSED)
		return fail("An emulator session is already open.");
	last_error[0] = '\0';
	device_failed = FALSE;
#if defined(NP2_HOST_SHARED)
	SDL_SetMainReady();
#endif
	if (!np2_sdl_configure(config, argc, argv))
		return fail(SDL_GetError());

	TRACEINIT();
	if (fontmng_init() != SUCCESS) {
		fail(SDL_GetError());
		TRACETERM();
		return NP2_HOST_ERROR;
	}
	keystat_initialize();
#if !defined(NP2_HOST_SHARED)
	if (sysmenu_create() != SUCCESS) {
		fail("Cannot create the emulator menu.");
		fontmng_deinit();
		TRACETERM();
		return NP2_HOST_ERROR;
	}
#endif
	taskmng_initialize();
	if (scrnmng_create(child) != SUCCESS)
		goto display_error;
	soundmng_initialize();
	commng_initialize();
	sysmng_initialize();
	if (!np2_session_open()) {
		fail("Cannot initialize the emulator core.");
		goto service_error;
	}
#if defined(SUPPORT_WAB)
	np2wab_init();
#endif
#if defined(SUPPORT_CL_GD5430)
	pc98_cirrus_vga_init();
#endif
	inputmng_init(scrnmng_window());
	if (taskmng_isavail()) {
		scrndraw_redraw();
		np2_session_reset();
		scrnmng_setmode(video_mode(np2oscfg.fullscreen, np2oscfg.rotation));
		check_audio();
	}
	if (!taskmng_isavail()) {
		if (!last_error[0])
			fail("Emulator startup was interrupted.");
		close_machine();
		goto service_error;
	}
	np2_sdl_reset_pacing();
	state = HOST_RUNNING;
	return NP2_HOST_OK;

service_error:
	close_services();
display_error:
	taskmng_exit();
	close_display();
	return NP2_HOST_ERROR;
}

int32_t np2_sdl_start(const char *config, int argc, char **argv) {
	return start_machine(config, argc, argv, NULL);
}

int32_t np2_host_open_embedded(const char *config_utf8, void *child_hwnd) {
#if defined(_WIN32)
	if (!child_hwnd)
		return fail("A child HWND is required.");
	return start_machine(config_utf8, 0, NULL, child_hwnd);
#else
	return fail("Embedded output requires Windows.");
#endif
}

int32_t np2_host_open(const char *config_utf8) { return np2_sdl_start(config_utf8, 0, NULL); }

static int32_t stop_result(void) {
	soundmng_stop();
	state = device_failed || scrnmng_failed() ? HOST_FAILED : HOST_STOPPED;
	return state == HOST_FAILED ? NP2_HOST_ERROR : NP2_HOST_EXIT;
}

int32_t np2_host_step(void) {
	int32_t result;
	if (state == HOST_CLOSED)
		return fail("Open the emulator before stepping.");
	if (state == HOST_STOPPED)
		return NP2_HOST_EXIT;
	if (state == HOST_FAILED)
		return NP2_HOST_ERROR;
	if (!taskmng_isavail())
		return stop_result();
	last_error[0] = '\0';
	check_audio();
	if (!taskmng_isavail())
		return stop_result();
	taskmng_rol();
	if (!taskmng_isavail())
		return stop_result();
	if (state == HOST_PAUSED)
		return NP2_HOST_WAIT;
	result = np2_sdl_advance();
	check_audio();
	return taskmng_isavail() ? result : stop_result();
}

static BOOL active(void) { return state == HOST_RUNNING || state == HOST_PAUSED; }

int32_t np2_host_set_video_mode(int32_t fullscreen, int32_t rotation) {
	if (!active() || rotation < 0 || rotation > 2)
		return fail("Invalid video mode or inactive session.");
	scrnmng_setmode(video_mode(fullscreen, rotation));
	return taskmng_isavail() ? NP2_HOST_OK : stop_result();
}

int32_t np2_host_set_frame_pacing(int32_t no_wait, int32_t interval) {
	if (!active() || interval < 0 || interval > 255)
		return fail("Invalid frame interval or inactive session.");
	np2oscfg.NOWAIT = no_wait != 0;
	np2oscfg.DRAW_SKIP = (UINT8)interval;
	np2_sdl_reset_pacing();
	return NP2_HOST_OK;
}

int32_t np2_host_set_mouse_capture(int32_t enabled) {
	if (!active())
		return fail("Cannot capture input without an active session.");
	inputmng_set_capture(enabled != 0);
	return taskmng_isavail() ? NP2_HOST_OK : stop_result();
}

int32_t np2_host_set_menu_active(int32_t open) {
	if (!active())
		return fail("Cannot change menu state without an active session.");
	inputmng_set_menu(open != 0);
	return taskmng_isavail() ? NP2_HOST_OK : stop_result();
}

int32_t np2_host_take_shortcuts(void) { return active() ? inputmng_take_shortcuts() : 0; }

int32_t np2_host_set_paused(int32_t paused) {
	if (state != HOST_RUNNING && state != HOST_PAUSED)
		return fail("Cannot pause an inactive session.");
	if ((state == HOST_PAUSED) == (paused != 0))
		return NP2_HOST_OK;
	inputmng_set_paused(paused != 0);
	if (paused) {
		soundmng_stop();
		state = HOST_PAUSED;
	} else {
		np2_sdl_reset_pacing();
		soundmng_play();
		state = HOST_RUNNING;
	}
	check_audio();
	return taskmng_isavail() ? NP2_HOST_OK : stop_result();
}

int32_t np2_host_reset(void) {
	if (state != HOST_RUNNING && state != HOST_PAUSED)
		return fail("Cannot reset an inactive session.");
	last_error[0] = '\0';
	np2_session_reset();
	np2_sdl_reset_pacing();
	if (state == HOST_PAUSED)
		soundmng_stop();
	check_audio();
	return taskmng_isavail() ? NP2_HOST_OK : stop_result();
}

void np2_host_close(void) {
	if (state == HOST_CLOSED)
		return;
	taskmng_exit();
	close_machine();
	close_services();
	close_display();
	state = HOST_CLOSED;
}
