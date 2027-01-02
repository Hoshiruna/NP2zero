// SPDX-License-Identifier: MIT
#include <compiler.h>

#if defined(_WIN32) && defined(NP2_HOST_SHARED)
	#include <commctrl.h>
	#include "embedded_input.h"
	#include "inputmng.h"
	#include "mousemng.h"

// Avalonia pumps messages for the SDL child. SDL may have no keyboard focus
// after the top-level window regains focus, even when the child has Win32 focus.
static HWND display;
static BOOL lost_focus;
static BOOL raw_active;
static BOOL shortcuts_active;

static struct
{
	UINT modifiers;
	UINT key;
	SDL_Scancode scancode;
	BOOL registered;
} bindings[] = {
	{ MOD_ALT, VK_TAB, SDL_SCANCODE_TAB },
	{ MOD_ALT | MOD_SHIFT, VK_TAB, SDL_SCANCODE_TAB },
	{ MOD_ALT, VK_ESCAPE, SDL_SCANCODE_ESCAPE },
	{ MOD_CONTROL, VK_ESCAPE, SDL_SCANCODE_ESCAPE },
	{ 0, VK_SNAPSHOT, SDL_SCANCODE_PRINTSCREEN }
};

static void set_shortcuts(BOOL enabled)
{
	if(shortcuts_active == enabled) {
		return;
	}
	shortcuts_active = enabled;
	for(int i = 0; i < (int)SDL_arraysize(bindings); ++i) {
		if(enabled) {
			bindings[i].registered = RegisterHotKey(display, i, bindings[i].modifiers, bindings[i].key);
			if(!bindings[i].registered) {
				SDL_LogWarn(SDL_LOG_CATEGORY_INPUT, "System shortcut %d unavailable (%lu)", i, GetLastError());
			}
		} else if(bindings[i].registered) {
			UnregisterHotKey(display, i);
			bindings[i].registered = FALSE;
		}
	}
}

static void shortcut_press(WPARAM id)
{
	if(id >= SDL_arraysize(bindings) || !bindings[id].registered) {
		return;
	}
	// WM_HOTKEY represents a complete accelerator, with no matching key-up.
	SDL_Event event;
	SDL_zero(event);
	event.key.scancode = bindings[id].scancode;
	event.type = SDL_EVENT_KEY_DOWN;
	event.key.down = true;
	SDL_PushEvent(&event);
	event.type = SDL_EVENT_KEY_UP;
	event.key.down = false;
	SDL_PushEvent(&event);
}

static void set_raw_mouse(BOOL enabled)
{
	if(raw_active == enabled) {
		return;
	}
	// Only one window in the process can own this usage. Leave other owners alone.
	RAWINPUTDEVICE devices[32];
	UINT capacity = SDL_arraysize(devices);
	UINT count = GetRegisteredRawInputDevices(devices, &capacity, sizeof(devices[0]));
	if(count == (UINT)-1) {
		SDL_LogWarn(SDL_LOG_CATEGORY_INPUT, "Cannot query raw input devices (%lu)", GetLastError());
		return;
	}
	RAWINPUTDEVICE mouse = { 1, 2, 0, display }; // Generic desktop, mouse, foreground only
	for(UINT i = 0; i < count; ++i) {
		if(devices[i].usUsagePage == mouse.usUsagePage && devices[i].usUsage == mouse.usUsage &&
			(!raw_active || devices[i].hwndTarget != display)) {
			raw_active = FALSE;
			return;
		}
	}
	if(!enabled) {
		mouse.dwFlags = RIDEV_REMOVE;
		mouse.hwndTarget = NULL;
	}
	if(RegisterRawInputDevices(&mouse, 1, sizeof(mouse))) {
		raw_active = enabled;
	} else {
		SDL_LogWarn(SDL_LOG_CATEGORY_INPUT, "Raw mouse registration failed (%lu)", GetLastError());
	}
}

static void raw_motion(HRAWINPUT handle)
{
	RAWINPUT input;
	UINT size = sizeof(input);
	if(GetRawInputData(handle, RID_INPUT, &input, &size, sizeof(input.header)) == (UINT)-1 ||
		input.header.dwType != RIM_TYPEMOUSE) {
		return;
	}
	if(input.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE) {
		// Remote desktops and tablets can supply absolute coordinates only.
		set_raw_mouse(FALSE);
		return;
	}
	SDL_Event event;
	SDL_zero(event);
	event.type = SDL_EVENT_MOUSE_MOTION;
	event.motion.xrel = (float)input.data.mouse.lLastX;
	event.motion.yrel = (float)input.data.mouse.lLastY;
	mousemng_event(&event);
}

void embedded_input_update(BOOL shortcuts, BOOL raw)
{
	if(display) {
		BOOL active = GetFocus() == display && GetForegroundWindow() == GetAncestor(display, GA_ROOT);
		set_shortcuts(active && shortcuts);
		set_raw_mouse(active && raw);
	}
}

static LRESULT CALLBACK display_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam, UINT_PTR id,
	DWORD_PTR data)
{
	(void)data;
	if(message == WM_LBUTTONDOWN && inputmng_can_drag_window()) {
		HWND owner = GetAncestor(hwnd, GA_ROOT);
		if(owner && owner != hwnd && !IsZoomed(owner) && (GetWindowLongPtr(owner, GWL_STYLE) & WS_CAPTION) != WS_CAPTION) {
			/* Let Windows move the captionless parent, including its normal snapping behavior. */
			POINT point = { (short)LOWORD(lparam), (short)HIWORD(lparam) };
			if(ClientToScreen(hwnd, &point)) {
				if(GetCapture() == hwnd) {
					ReleaseCapture();
				}
				return SendMessage(owner, WM_NCLBUTTONDOWN, HTCAPTION, MAKELPARAM(point.x, point.y));
			}
		}
	}
	if(message == WM_KILLFOCUS || message == WM_NCDESTROY) {
		lost_focus = TRUE;
		embedded_input_update(FALSE, FALSE);
		if(message == WM_NCDESTROY) {
			RemoveWindowSubclass(hwnd, display_proc, id);
			display = NULL;
		}
	} else if((message == WM_INPUT || message == WM_HOTKEY) && GetFocus() == hwnd &&
		GetForegroundWindow() == GetAncestor(hwnd, GA_ROOT)) {
		if(message == WM_INPUT && raw_active && GET_RAWINPUT_CODE_WPARAM(wparam) == RIM_INPUT) {
			raw_motion((HRAWINPUT)lparam);
		} else if(message == WM_HOTKEY && shortcuts_active) {
			shortcut_press(wparam);
		}
	}
	return DefSubclassProc(hwnd, message, wparam, lparam);
}

void embedded_input_init(HWND child)
{
	lost_focus = FALSE;
	if(SetWindowSubclass(child, display_proc, 1, 0)) {
		display = child;
	} else {
		SDL_LogWarn(SDL_LOG_CATEGORY_INPUT, "Could not attach input to the display");
	}
}

BOOL embedded_input_raw(void)
{
	return raw_active;
}

BOOL embedded_input_lost_focus(void)
{
	BOOL lost = lost_focus;
	lost_focus = FALSE;
	return lost;
}

void embedded_input_deinit(void)
{
	embedded_input_update(FALSE, FALSE);
	if(display) {
		RemoveWindowSubclass(display, display_proc, 1);
	}
	display = NULL;
	raw_active = FALSE;
	lost_focus = FALSE;
}
#endif
