/* === NP2 threading library === (c) 2019 AZO */
#include "../../../platform/shared/runtime/np2_thread.h"
#include <stdio.h>

#define THREAD_NUM 4

static NP2_Semaphore_t gate;

static void *worker(void *arg) {
	NP2_Semaphore_Wait(&gate);
	return arg;
}

int main(void) {
	int ids[THREAD_NUM];
	NP2_Thread_t threads[THREAD_NUM];
	int i, started;
	int ok = 1;
	if (!NP2_Semaphore_Create(&gate, 0))
		return 1;
	for (started = 0; started < THREAD_NUM; started++) {
		ids[started] = started;
		if (!NP2_Thread_Create(&threads[started], worker, &ids[started]))
			break;
	}
	for (i = 0; i < started; i++)
		NP2_Semaphore_Release(&gate);
	for (i = 0; i < started; i++) {
		void *result = NULL;
		NP2_Thread_Wait(&threads[i], &result);
		if (result != &ids[i] || threads[i] != NULL)
			ok = 0;
		else
			printf("Joined worker %d\n", ids[i]);
	}
	NP2_Semaphore_Destroy(&gate);
	return !(started == THREAD_NUM && ok);
}
