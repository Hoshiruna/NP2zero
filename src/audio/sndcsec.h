/**
 * @file	sndcsec.h
 * @brief	Interface of the critical section for sound
 */

#pragma once

#include <runtime/np2_thread.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(SOUND_CRITICAL)
extern NP2_Mutex_t sound_lock;
#define SNDCSEC_INIT NP2_Mutex_Create(&sound_lock)
#define SNDCSEC_TERM NP2_Mutex_Destroy(&sound_lock)
#define SNDCSEC_ENTER NP2_Mutex_Lock(sound_lock)
#define SNDCSEC_LEAVE NP2_Mutex_Unlock(sound_lock)
#else
#define SNDCSEC_INIT 1
#define SNDCSEC_TERM ((void)0)
#define SNDCSEC_ENTER ((void)0)
#define SNDCSEC_LEAVE ((void)0)
#endif

#ifdef __cplusplus
}
#endif
