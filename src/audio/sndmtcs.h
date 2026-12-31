/** Recursive locks for sound chips shared with the emulation thread. */
#pragma once

#if defined(SUPPORT_MULTITHREAD)
#include <runtime/np2_thread.h>

#define SNDMTCS_DECL(n) static NP2_Mutex_t n##_cs
#define SNDMTCS_ENTER(n) NP2_Mutex_Lock(n##_cs)
#define SNDMTCS_LEAVE(n) NP2_Mutex_Unlock(n##_cs)
#define SNDMTCS_INIT(n) NP2_Mutex_Create(&n##_cs)
#define SNDMTCS_TERM(n) NP2_Mutex_Destroy(&n##_cs)
#else
#define SNDMTCS_DECL(n)
#define SNDMTCS_ENTER(n) ((void)0)
#define SNDMTCS_LEAVE(n) ((void)0)
#endif
