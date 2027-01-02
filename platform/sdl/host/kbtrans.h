#pragma once

#include <compiler.h>

UINT8 sdlkbd_translate(SDL_Scancode key, SDL_Keymod modifiers);
bool sdlkbd_type_character(UINT sjis, int kanji_mode);
