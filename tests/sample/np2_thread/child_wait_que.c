/* === NP2 threading library === (c) 2019 AZO */
#include "../../../platform/shared/runtime/np2_thread.h"
#include "../../../platform/shared/runtime/np2_waitqueue.h"
#include <stdlib.h>

static void *consume(void *arg) {
	NP2_WaitQueue_t *queue = arg;
	void *item;
	int count = 0;
	while (NP2_WaitQueue_Shift_Wait(queue, &item)) {
		count++;
		free(item);
	}
	return count == 2 ? queue : NULL;
}

static int check_pointers(NP2_WaitQueue_t *queue) {
	NP2_Thread_t thread;
	void *result = NULL;
	void *item;
	int ok;
	if (!queue)
		return 0;
	if (NP2_WaitQueue_Shift(queue, &item) || !NP2_Thread_Create(&thread, consume, queue)) {
		NP2_WaitQueue_Destroy(queue);
		return 0;
	}
	item = malloc(1);
	if (item && NP2_WaitQueue_Append(queue, item))
		NP2_WaitQueue_Append(queue, NULL);
	else
		free(item);
	NP2_WaitQueue_Close(queue);
	NP2_Thread_Wait(&thread, &result);
	ok = result == queue;
	NP2_WaitQueue_Destroy(queue);
	return ok;
}

static int check_integers(void) {
	NP2_WaitQueue_t *queue = NP2_WaitQueue_RingInt_Create(1);
	int value, ok;
	if (!queue)
		return 0;
	ok = NP2_WaitQueue_RingInt_Append(queue, 0) && !NP2_WaitQueue_RingInt_Append(queue, 1) &&
	     NP2_WaitQueue_RingInt_Shift(queue, &value) && value == 0 &&
	     NP2_WaitQueue_RingInt_Append(queue, 2);
	NP2_WaitQueue_Close(queue);
	ok = ok && !NP2_WaitQueue_RingInt_Append(queue, 3) &&
	     NP2_WaitQueue_RingInt_Shift_Wait(queue, &value) && value == 2 &&
	     !NP2_WaitQueue_RingInt_Shift_Wait(queue, &value);
	NP2_WaitQueue_Destroy(queue);
	return ok;
}

int main(void) {
	return !(check_integers() && check_pointers(NP2_WaitQueue_Ring_Create(2)) &&
	         check_pointers(NP2_WaitQueue_List_Create()));
}
