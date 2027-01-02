#pragma once

enum {
	KEY_ENTER = 0x01,
	NP2_KEY_UP = 0x10,
	NP2_KEY_DOWN = 0x20,
	NP2_KEY_LEFT = 0x40,
	NP2_KEY_RIGHT = 0x80
};

void inputmng_init(SDL_Window *window);
void inputmng_deinit(void);
int inputmng_take_shortcuts(void);
BOOL inputmng_fast_forward(void);
void inputmng_set_capture(BOOL enabled);
BOOL inputmng_can_drag_window(void);
void inputmng_set_menu(BOOL open);
void inputmng_set_paused(BOOL paused);
void inputmng_sync_focus(void);
void inputmng_event(const SDL_Event *event);
