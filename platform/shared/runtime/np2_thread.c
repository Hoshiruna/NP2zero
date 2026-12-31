/* === NP2 threading library === (c) 2019 AZO */
#include "np2_thread.h"
#include <SDL3/SDL_atomic.h>
#include <SDL3/SDL_mutex.h>
#include <SDL3/SDL_thread.h>
#include <stdlib.h>

struct NP2_Thread {
	SDL_Thread *handle;
	SDL_AtomicInt refs;
	void *(*run)(void *);
	void *arg;
	void *result;
};

static void release_thread(NP2_Thread_t thread) {
	if (SDL_AtomicDecRef(&thread->refs))
		free(thread);
}

static int SDLCALL run_thread(void *userdata) {
	NP2_Thread_t thread = userdata;
	thread->result = thread->run(thread->arg);
	release_thread(thread);
	return 0;
}

int NP2_Thread_Create(NP2_Thread_t *out, void *(*run)(void *), void *arg) {
	NP2_Thread_t thread;
	*out = NULL;
	if (!run)
		return 0;
	thread = calloc(1, sizeof(*thread));
	if (!thread)
		return 0;

	/* The worker may finish before Create returns or outlive a detached handle. */
	SDL_SetAtomicInt(&thread->refs, 2);
	thread->run = run;
	thread->arg = arg;
	thread->handle = SDL_CreateThread(run_thread, "NP2 worker", thread);
	if (!thread->handle) {
		free(thread);
		return 0;
	}
	*out = thread;
	return 1;
}

void NP2_Thread_Wait(NP2_Thread_t *thread, void **result) {
	if (!*thread)
		return;
	SDL_WaitThread((*thread)->handle, NULL);
	if (result)
		*result = (*thread)->result;
	release_thread(*thread);
	*thread = NULL;
}

void NP2_Thread_Detach(NP2_Thread_t *thread) {
	if (!*thread)
		return;
	SDL_DetachThread((*thread)->handle);
	release_thread(*thread);
	*thread = NULL;
}

int NP2_Semaphore_Create(NP2_Semaphore_t *sem, unsigned count) {
	*sem = SDL_CreateSemaphore(count);
	return *sem != NULL;
}

void NP2_Semaphore_Destroy(NP2_Semaphore_t *sem) {
	if (*sem)
		SDL_DestroySemaphore(*sem);
	*sem = NULL;
}

void NP2_Semaphore_Wait(NP2_Semaphore_t *sem) { SDL_WaitSemaphore(*sem); }

void NP2_Semaphore_Release(NP2_Semaphore_t *sem) { SDL_SignalSemaphore(*sem); }

int NP2_Mutex_Create(NP2_Mutex_t *mutex) {
	if (!*mutex)
		*mutex = SDL_CreateMutex();
	return *mutex != NULL;
}

void NP2_Mutex_Destroy(NP2_Mutex_t *mutex) {
	if (*mutex)
		SDL_DestroyMutex(*mutex);
	*mutex = NULL;
}

void NP2_Mutex_Lock(NP2_Mutex_t mutex) {
	if (mutex)
		SDL_LockMutex(mutex);
}

void NP2_Mutex_Unlock(NP2_Mutex_t mutex) {
	if (mutex)
		SDL_UnlockMutex(mutex);
}
