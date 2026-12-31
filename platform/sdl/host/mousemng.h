#pragma once

#ifdef __cplusplus
extern "C" {
#endif

void mousemng_reset(void);
void mousemng_event(const SDL_Event *event);
UINT8 mousemng_getstat(SINT16 *x, SINT16 *y, int clear);

#ifdef __cplusplus
}
#endif
