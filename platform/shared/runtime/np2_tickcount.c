#include "np2_tickcount.h"
#include <SDL3/SDL_timer.h>

static int64_t initcount;

uint64_t NP2_TickCount_Milliseconds(void) { return SDL_GetTicks(); }

void NP2_Sleep_ms(uint32_t ms) { SDL_Delay(ms); }

int64_t NP2_TickCount_GetCount(void) { return (int64_t)SDL_GetPerformanceCounter(); }

int64_t NP2_TickCount_GetFrequency(void) { return (int64_t)SDL_GetPerformanceFrequency(); }

void NP2_TickCount_Initialize(void) { initcount = NP2_TickCount_GetCount(); }

int64_t NP2_TickCount_GetCountFromInit(void) { return NP2_TickCount_GetCount() - initcount; }
