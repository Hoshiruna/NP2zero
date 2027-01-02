#include <compiler.h>
#include "inputmng.h"
#include "host_internal.h"
#include "joymng.h"
#include "kbtrans.h"
#include "mousemng.h"
#include "np2.h"
#include "scrnmng.h"
#include "sysmenu.h"
#include <pccore.h>
#include <audio/sound.h>
#include <audio/fmboard.h>
#include <keystat.h>
#include <menu/base/menubase.h>
#include <input/np2_input.h>
#if defined(NP2_HOST_SHARED) && defined(SUPPORT_WAB) && defined(SUPPORT_CL_GD5430)
	#include <video/wab/wab.h>
	#include <video/wab/cirrus_vga_extern.h>
#endif
#if defined(_WIN32) && defined(NP2_HOST_SHARED)
	#include "embedded_input.h"
#endif

static SDL_Window *window;
static NP2Keyboard keyboard;
static BOOL focused;
static BOOL paused;
static BOOL menu_open;
static BOOL capture_mouse;
static int shortcuts;
static float wheel_delta[2];
static BOOL fast_forward_held;

BOOL inputmng_fast_forward(void)
{
	return np2oscfg.NOWAIT || fast_forward_held;
}

static void hold_fast_forward(BOOL held)
{
	if(fast_forward_held != held) {
		fast_forward_held = held;
		if(!np2oscfg.NOWAIT) {
			np2_sdl_reset_pacing();
		}
	}
}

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
	if(!embedded_input_raw() && anchored && anchor.x == center.x && anchor.y == center.y) {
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
		hold_fast_forward(FALSE);
		np2_keyboard_release(&keyboard, send_key);
		SDL_zero(wheel_delta);
		mousemng_reset();
	}
	joymng_suspend(!active);
#if defined(NP2_HOST_SHARED)
	if(np2oscfg.syskhook && !SDL_SetWindowKeyboardGrab(window, active)) {
		SDL_LogWarn(SDL_LOG_CATEGORY_INPUT, "Keyboard grab: %s", SDL_GetError());
	}
#endif
#if defined(_WIN32) && defined(NP2_HOST_SHARED)
	if (child) {
		BOOL hide = active && capture_mouse;
		embedded_input_update(active && np2oscfg.syskhook && !SDL_GetWindowKeyboardGrab(window),
			hide && np2oscfg.rawmouse);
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
	if(embedded_input_lost_focus() && focused) {
		focused = FALSE;
		SDL_ResetKeyboard();
		update_capture();
	}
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
	if(child && (np2oscfg.rawmouse || np2oscfg.syskhook)) {
		embedded_input_init(child);
	}
#endif
	window = target;
	focused = (SDL_GetWindowFlags(target) & SDL_WINDOW_INPUT_FOCUS) != 0;
	paused = FALSE;
	menu_open = FALSE;
	shortcuts = 0;
#if defined(NP2_HOST_SHARED)
	capture_mouse = FALSE;
	#if defined(_WIN32)
	SDL_SetHint(SDL_HINT_WINDOWS_CLOSE_ON_ALT_F4, "0");
	#endif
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
	embedded_input_deinit();
	SDL_ResetHint(SDL_HINT_WINDOWS_CLOSE_ON_ALT_F4);
	child = NULL;
#endif
	window = NULL;
}

void inputmng_set_paused(BOOL value) {
	paused = value;
	update_capture();
}

BOOL inputmng_can_drag_window(void)
{
	return !capture_mouse && !np2oscfg.mouse_nc && !menu_open && !scrnmng_isfullscreen();
}

void inputmng_set_capture(BOOL enabled) {
	capture_mouse = enabled;
	SDL_zero(wheel_delta);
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

#if defined(NP2_HOST_SHARED)
static bool handle_f12(bool down)
{
	switch(np2oscfg.f12copy) {
		case NP2_F12_CAPTURE:
			if(down) {
				shortcuts ^= NP2_HOST_CAPTURE;
			}
			return true;
		case NP2_F12_HOLD:
			hold_fast_forward(down);
			return true;
		case NP2_F12_TOGGLE:
			if(down) {
				shortcuts ^= NP2_HOST_TOGGLE_NOWAIT;
			}
			return true;
		case NP2_F12_RELAY:
	#if defined(SUPPORT_WAB) && defined(SUPPORT_CL_GD5430)
			if(down && np2clvga.enabled && cirrusvga_opaque) {
				np2wab_setRelayState(np2wab.relay ? 0 : 1);
			}
	#endif
			return true;
		case NP2_F12_NONE:
			return true;
		default:
			return false;
	}
}
#endif

static void keyboard_event(const SDL_KeyboardEvent *key) {
	if (key->repeat)
		return;
#if defined(NP2_HOST_SHARED)
	if(key->scancode == SDL_SCANCODE_F12 && handle_f12(key->down)) {
		return;
	}
	if(np2oscfg.syskhook && key->down && key->scancode == SDL_SCANCODE_SCROLLLOCK &&
		(key->mod & SDL_KMOD_CTRL) && (key->mod & SDL_KMOD_ALT)) {
		np2_host_send_cad();
		return;
	}
#endif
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
		if(!np2oscfg.syskhook && (key->mod & SDL_KMOD_GUI)) {
			return;
		}
	}
	uint8_t code = key->down ? sdlkbd_translate(key->scancode, key->mod) : 0;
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

static void step_mouse_speed(bool faster)
{
	static const int ratios[][2] = { { 1, 4 }, { 1, 3 }, { 1, 2 }, { 1, 1 }, { 3, 2 }, { 2, 1 }, { 3, 1 } };
	int count = (int)SDL_arraysize(ratios);
	for(int i = 0; i < count; ++i) {
		const int* ratio = ratios[faster ? i : count - 1 - i];
		int difference = ratio[0] * np2oscfg.mousediv - ratio[1] * np2oscfg.mousemul;
		if(faster ? difference > 0 : difference < 0) {
			np2oscfg.mousemul = (SINT16)ratio[0];
			np2oscfg.mousediv = (SINT16)ratio[1];
			break;
		}
	}
}

static void mouse_wheel(const SDL_MouseWheelEvent* wheel)
{
	enum
	{
		VOLUME = 1,
		SPEED,
		ARROWS,
		ROLL
	};
	bool modified = (SDL_GetModState() & (SDL_KMOD_CTRL | SDL_KMOD_SHIFT)) != 0;
	UINT8 action = modified ? np2oscfg.wheelac2 : np2oscfg.wheelact;
	if(menu_open || !action) {
		return;
	}

	float* delta = &wheel_delta[modified];
	*delta += wheel->direction == SDL_MOUSEWHEEL_FLIPPED ? -wheel->y : wheel->y;
	int steps = (int)*delta;
	*delta -= steps;
	if(!steps) {
		return;
	}
	if(action == VOLUME) {
#if !defined(DISABLE_SOUND)
		np2cfg.vol_master = (UINT8)SDL_clamp(np2cfg.vol_master + steps * 2, 0, 100);
		fmboard_updatevolume();
#endif
		return;
	}

	bool up = steps > 0;
	for(int i = 0; i < SDL_abs(steps); ++i) {
		if(action == SPEED) {
			step_mouse_speed(up);
			continue;
		}
		/* Roll Down scrolls the page up on the PC-98. */
		UINT8 code = action == ROLL ? (up ? 0x37 : 0x36) : (up ? 0x3a : 0x3d);
		if(!keyboard.references[code]) {
			send_key(code, true);
			send_key(code, false);
		}
	}
}

void inputmng_event(const SDL_Event *event) {
	if (event->type == SDL_EVENT_JOYSTICK_REMOVED) {
		joymng_removed(event->jdevice.which);
		return;
	}
#if defined(_WIN32) && defined(NP2_HOST_SHARED)
	if(child &&
		((capture_mouse && event->type == SDL_EVENT_MOUSE_MOTION) ||
			event->type == SDL_EVENT_WINDOW_FOCUS_LOST ||
			event->type == SDL_EVENT_WINDOW_FOCUS_GAINED)) {
		return;
	}
#endif
	if (event->type == SDL_EVENT_WINDOW_FOCUS_LOST ||
	    event->type == SDL_EVENT_WINDOW_FOCUS_GAINED) {
		focused = event->type == SDL_EVENT_WINDOW_FOCUS_GAINED;
		update_capture();
		return;
	}
#if defined(NP2_HOST_SHARED)
	if(event->type == SDL_EVENT_WINDOW_CLOSE_REQUESTED || event->type == SDL_EVENT_QUIT) {
		shortcuts |= NP2_HOST_CLOSE;
		return;
	}
	if (menu_open)
		return;
	/* The child HWND receives key events even when the guest is paused. */
	if (focused && event->type == SDL_EVENT_KEY_DOWN && !event->key.repeat) {
		SDL_Scancode key = event->key.scancode;
		if (key == SDL_SCANCODE_F11) {
			shortcuts |= NP2_HOST_MENU;
			return;
		}
		if(event->key.mod & SDL_KMOD_ALT) {
			if(key == SDL_SCANCODE_RETURN && (np2oscfg.shortcut & 1)) {
				shortcuts ^= NP2_HOST_FULLSCREEN;
				return;
			}
			if(key == SDL_SCANCODE_F4 && (np2oscfg.shortcut & 2)) {
				shortcuts |= NP2_HOST_CLOSE;
				return;
			}
		}
	}
	if(focused && event->type == SDL_EVENT_MOUSE_BUTTON_DOWN && event->button.button == SDL_BUTTON_MIDDLE) {
		shortcuts ^= NP2_HOST_CAPTURE;
		return;
	}
	if(!capture_mouse && !np2oscfg.mouse_nc &&
		(event->type == SDL_EVENT_MOUSE_MOTION || event->type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
			event->type == SDL_EVENT_MOUSE_BUTTON_UP || event->type == SDL_EVENT_MOUSE_WHEEL)) {
		return;
	}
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
	case SDL_EVENT_MOUSE_WHEEL:
		mouse_wheel(&event->wheel);
		break;
	}
}
