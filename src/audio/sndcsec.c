/**
 * @file	sndcsec.c
 * @brief	Implementation of the critical section for sound
 */

#include <compiler.h>
#include "sndcsec.h"

#if defined(SOUND_CRITICAL)
NP2_Mutex_t sound_lock;
#endif
