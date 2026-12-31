#include <compiler.h>
#include "inputmng.h"
#include "host_internal.h"
#include "joymng.h"
#include "kbtrans.h"
#include "mousemng.h"
#include "np2.h"
#include "scrnmng.h"
#include "sysmenu.h"
#include <keystat.h>
#include <menu/base/menubase.h>
#include <input/np2_input.h>

static SDL_Window *window;
static NP2Keyboard keyboard;
static BOOL focused;
static BOOL paused;
static BOOL menu_open;
static BOOL capture_mouse;
static int shortcuts;

#if defined(_WIN32) && defined(NP2_HOST_SHARED)
static HWND child;
static BOOL cursor_hidden;
static POINT anchor;
static BOOL anchored;

/* SDL relative mode relies on the foreground HWND, which is the Avalonia
   parent. Measure SDL desktop coordinates around the child's screen center. */
static void sample_child_mouse(void) {
	RECT rect;
	if (!GetClientRect(child, &rect) || !rect.right || !rect.bottom)
		return;
	POINT center = {rect.right / 2, rect.bottom / 2};
	if (!ClientToScreen(child, &center))
		return;
	float x, y;
	SDL_GetGlobalMouseState(&x, &y);
	if (anchored && x == center.x && y == center.y)
		return;
	if (anchored && anchor.x == center.x && anchor.y == center.y) {
		SDL_Event motion;
		SDL_zero(motion);
		motion.type = SDL_EVENT_MOUSE_MOTION;
		motion.motion.xrel = x - center.x;
		motion.motion.yrel = y - center.y;
		mousemng_event(&motion);
	}
	anchor = center;
	anchored = SDL_WarpMouseGlobal((float)center.x, (float)center.y);
	if (!anchored)
		np2_sdl_report_error("SDL3 mouse capture", SDL_GetError());
}
#endif

int inputmng_take_shortcuts(void) {
	int pending = shortcuts;
	shortcuts = 0;
	return pending;
}

static void send_key(uint8_t code, bool down) {
	if (down)
		keystat_keydown(code);
	else
		keystat_keyup(code);
}

static void update_capture(void) {
	if (!window)
		return;
	bool active = focused && !paused && !menu_open;
	if (!active) {
		np2_keyboard_release(&keyboard, send_key);
		mousemng_reset();
	}
	joymng_suspend(!active);
#if defined(_WIN32) && defined(NP2_HOST_SHARED)
	if (child) {
		BOOL hide = active && capture_mouse;
		if (hide != cursor_hidden) {
			if (!(hide ? SDL_HideCursor() : SDL_ShowCursor())) {
				np2_sdl_report_error("SDL3 mouse capture", SDL_GetError());
				return;
			}
			cursor_hidden = hide;
			anchored = FALSE;
		}
		return;
	}
#endif
#if !defined(DEBUG) || defined(NP2_HOST_SHARED)
	if (!SDL_SetWindowRelativeMouseMode(window, active && capture_mouse)) {
#if defined(NP2_HOST_SHARED)
		if (active)
			np2_sdl_report_error("SDL3 mouse capture", SDL_GetError());
#else
		fprintf(stderr, "SDL3 mouse capture: %s\n", SDL_GetError());
#endif
	}
#endif
}

void inputmng_sync_focus(void) {
#if defined(_WIN32) && defined(NP2_HOST_SHARED)
	if (!child)
		return;
	BOOL active = GetFocus() == child && GetForegroundWindow() == GetAncestor(child, GA_ROOT);
	if (focused != active) {
		focused = active;
		if (!focused)
			SDL_ResetKeyboard();
		update_capture();
	}
	if (cursor_hidden && focused)
		sample_child_mouse();
#endif
}

void inputmng_init(SDL_Window *target) {
#if defined(_WIN32) && defined(NP2_HOST_SHARED)
	if (SDL_GetWindowFlags(target) & SDL_WINDOW_EXTERNAL)
		child = (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(target),
		                                     SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
#endif
	window = target;
	focused = (SDL_GetWindowFlags(target) & SDL_WINDOW_INPUT_FOCUS) != 0;
	paused = FALSE;
	menu_open = FALSE;
	shortcuts = 0;
#if defined(NP2_HOST_SHARED)
	capture_mouse = FALSE;
#else
	capture_mouse = TRUE;
#endif
	mousemng_reset();
	joymng_initialize();
	update_capture();
}

void inputmng_deinit(void) {
	focused = FALSE;
	update_capture();
	joymng_deinitialize();
#if defined(_WIN32) && defined(NP2_HOST_SHARED)
	child = NULL;
#endif
	window = NULL;
}

void inputmng_set_paused(BOOL value) {
	paused = value;
	update_capture();
}

void inputmng_set_capture(BOOL enabled) {
	capture_mouse = enabled;
	mousemng_reset();
	update_capture();
}

void inputmng_set_menu(BOOL open) {
	menu_open = open;
	update_capture();
}

#if !defined(NP2_HOST_SHARED)
static void menu_key(SDL_Scancode key) {
	switch (key) {
	case SDL_SCANCODE_ESCAPE:
		menubase_close();
		break;
	case SDL_SCANCODE_RETURN:
	case SDL_SCANCODE_KP_ENTER:
		menubase_key(KEY_ENTER);
		break;
	case SDL_SCANCODE_UP:
		menubase_key(NP2_KEY_UP);
		break;
	case SDL_SCANCODE_DOWN:
		menubase_key(NP2_KEY_DOWN);
		break;
	case SDL_SCANCODE_LEFT:
		menubase_key(NP2_KEY_LEFT);
		break;
	case SDL_SCANCODE_RIGHT:
		menubase_key(NP2_KEY_RIGHT);
		break;
	default:
		break;
	}
}

#endif

static void keyboard_event(const SDL_KeyboardEvent *key) {
	if (key->repeat)
		return;
	if (key->down) {
#if !defined(NP2_HOST_SHARED)
		if (key->scancode == SDL_SCANCODE_F11) {
			if (menu_open)
				menubase_close();
			else
				sysmenu_menuopen(0, 0, 0);
			return;
		}
		if (key->scancode == SDL_SCANCODE_F && (key->mod & SDL_KMOD_GUI)) {
			changescreen(scrnmode ^ SCRNMODE_FULLSCREEN);
			return;
		}
		if (menu_open) {
			menu_key(key->scancode);
			return;
		}
#endif
		/* Reserve the system modifier for desktop shortcuts. */
		if (key->mod & SDL_KMOD_GUI)
			return;
	}
	uint8_t code = key->down ? sdlkbd_translate(key->scancode) : 0;
	np2_keyboard_event(&keyboard, key, code, send_key);
}

static void move_menu(float x, float y, int button) {
	int mx, my;
	if (scrnmng_map_point(x, y, &mx, &my))
		menubase_moving(mx, my, button);
}

static void mouse_button(const SDL_Event *event) {
	const SDL_MouseButtonEvent *button = &event->button;
#if !defined(NP2_HOST_SHARED)
	if (button->button == SDL_BUTTON_MIDDLE && button->down) {
		if (menu_open) {
			menubase_close();
		} else {
			int width, height;
			scrnmng_getsize(&width, &height);
			sysmenu_menuopen(0, width / 2, height / 2);
		}
		return;
	}
#endif
	if (menu_open) {
		if (button->button == SDL_BUTTON_LEFT)
			move_menu(button->x, button->y, button->down ? 1 : 2);
	} else {
		mousemng_event(event);
#if defined(__IPHONEOS__)
		if (button->button == SDL_BUTTON_LEFT && !button->down) {
			if (SDL_TextInputActive(window))
				SDL_StopTextInput(window);
			else if (button->y >= 320)
				SDL_StartTextInput(window);
		}
#endif
	}
}

void inputmng_event(const SDL_Event *event) {
	if (event->type == SDL_EVENT_JOYSTICK_REMOVED) {
		joymng_removed(event->jdevice.which);
		return;
	}
#if defined(_WIN32) && defined(NP2_HOST_SHARED)
	if (child &&
	    (event->type == SDL_EVENT_MOUSE_MOTION || event->type == SDL_EVENT_WINDOW_FOCUS_LOST ||
	     event->type == SDL_EVENT_WINDOW_FOCUS_GAINED))
		return;
#endif
	if (event->type == SDL_EVENT_WINDOW_FOCUS_LOST ||
	    event->type == SDL_EVENT_WINDOW_FOCUS_GAINED) {
		focused = event->type == SDL_EVENT_WINDOW_FOCUS_GAINED;
		update_capture();
		return;
	}
#if defined(NP2_HOST_SHARED)
	if (menu_open)
		return;
	/* The child HWND receives key events even when the guest is paused. */
	if (focused && event->type == SDL_EVENT_KEY_DOWN && !event->key.repeat) {
		SDL_Scancode key = event->key.scancode;
		if (key == SDL_SCANCODE_F11) {
			shortcuts |= NP2_HOST_MENU;
			return;
		}
		if (key == SDL_SCANCODE_F12) {
			shortcuts ^= NP2_HOST_CAPTURE;
			return;
		}
		if (key == SDL_SCANCODE_RETURN && (event->key.mod & SDL_KMOD_ALT)) {
			shortcuts ^= NP2_HOST_FULLSCREEN;
			return;
		}
	}
	if (!capture_mouse &&
	    (event->type == SDL_EVENT_MOUSE_MOTION || event->type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
	     event->type == SDL_EVENT_MOUSE_BUTTON_UP))
		return;
#endif
	if (!focused || paused)
		return;
	switch (event->type) {
	case SDL_EVENT_KEY_DOWN:
	case SDL_EVENT_KEY_UP:
		keyboard_event(&event->key);
		break;
	case SDL_EVENT_MOUSE_MOTION:
		if (menu_open)
			move_menu(event->motion.x, event->motion.y, 0);
		else
			mousemng_event(event);
		break;
	case SDL_EVENT_MOUSE_BUTTON_DOWN:
	case SDL_EVENT_MOUSE_BUTTON_UP:
		mouse_button(event);
		break;
	}
}
