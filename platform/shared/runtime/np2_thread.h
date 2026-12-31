/* === NP2 threading library === (c) 2019 AZO */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

typedef struct NP2_Thread *NP2_Thread_t;
typedef struct SDL_Semaphore *NP2_Semaphore_t;
typedef struct SDL_Mutex *NP2_Mutex_t;

/* Creation returns nonzero on success. Wait and detach consume the handle.
   A worker returns its result directly to the waiting thread. */
int NP2_Thread_Create(NP2_Thread_t *thread, void *(*run)(void *), void *arg);
void NP2_Thread_Wait(NP2_Thread_t *thread, void **result);
void NP2_Thread_Detach(NP2_Thread_t *thread);

int NP2_Semaphore_Create(NP2_Semaphore_t *sem, unsigned count);
void NP2_Semaphore_Destroy(NP2_Semaphore_t *sem);
void NP2_Semaphore_Wait(NP2_Semaphore_t *sem);
void NP2_Semaphore_Release(NP2_Semaphore_t *sem);

int NP2_Mutex_Create(NP2_Mutex_t *mutex);
void NP2_Mutex_Destroy(NP2_Mutex_t *mutex);
void NP2_Mutex_Lock(NP2_Mutex_t mutex);
void NP2_Mutex_Unlock(NP2_Mutex_t mutex);

#ifdef __cplusplus
}
#endif
