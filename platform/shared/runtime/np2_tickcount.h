#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Milliseconds for host deadlines. Performance counter values use their own frequency. */
uint64_t NP2_TickCount_Milliseconds(void);
void NP2_Sleep_ms(uint32_t ms);
int64_t NP2_TickCount_GetCount(void);
int64_t NP2_TickCount_GetFrequency(void);

/* Set the baseline before starting worker threads. */
void NP2_TickCount_Initialize(void);
int64_t NP2_TickCount_GetCountFromInit(void);

#ifdef __cplusplus
}
#endif
