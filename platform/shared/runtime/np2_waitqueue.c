/* === NP2 threading library === (c) 2019 AZO */
#include "np2_waitqueue.h"
#include <SDL3/SDL_mutex.h>
#include <stdlib.h>

typedef union {
	void *ptr;
	int number;
} Value;

typedef struct Node {
	struct Node *next;
	Value value;
} Node;

enum QueueType { POINTER_RING, INTEGER_RING, POINTER_LIST };

struct NP2_WaitQueue {
	SDL_Mutex *lock;
	SDL_Condition *ready;
	enum QueueType type;
	int closed;
	Value *ring;
	unsigned capacity, head, tail, count;
	Node *first, *last;
};

static NP2_WaitQueue_t *create_queue(enum QueueType type, unsigned capacity) {
	NP2_WaitQueue_t *queue;
	if (type != POINTER_LIST && !capacity)
		return NULL;
	queue = calloc(1, sizeof(*queue));
	if (!queue)
		return NULL;
	queue->type = type;
	queue->capacity = capacity;
	if (capacity) {
		queue->ring = calloc(capacity, sizeof(Value));
		if (!queue->ring)
			goto failed;
	}
	queue->lock = SDL_CreateMutex();
	if (!queue->lock)
		goto failed;
	queue->ready = SDL_CreateCondition();
	if (!queue->ready)
		goto failed;
	return queue;

failed:
	NP2_WaitQueue_Destroy(queue);
	return NULL;
}

NP2_WaitQueue_t *NP2_WaitQueue_Ring_Create(unsigned capacity) {
	return create_queue(POINTER_RING, capacity);
}

NP2_WaitQueue_t *NP2_WaitQueue_RingInt_Create(unsigned capacity) {
	return create_queue(INTEGER_RING, capacity);
}

NP2_WaitQueue_t *NP2_WaitQueue_List_Create(void) { return create_queue(POINTER_LIST, 0); }

void NP2_WaitQueue_Close(NP2_WaitQueue_t *queue) {
	SDL_LockMutex(queue->lock);
	queue->closed = 1;
	SDL_BroadcastCondition(queue->ready);
	SDL_UnlockMutex(queue->lock);
}

static int append(NP2_WaitQueue_t *queue, Value value) {
	int added = 0;
	SDL_LockMutex(queue->lock);
	if (queue->closed)
		goto done;
	if (queue->type == POINTER_LIST) {
		Node *node = malloc(sizeof(*node));
		if (!node)
			goto done;
		node->value = value;
		node->next = NULL;
		if (queue->last)
			queue->last->next = node;
		else
			queue->first = node;
		queue->last = node;
	} else {
		if (queue->count == queue->capacity)
			goto done;
		queue->ring[queue->tail] = value;
		queue->tail = (queue->tail + 1) % queue->capacity;
	}
	queue->count++;
	added = 1;
	SDL_SignalCondition(queue->ready);
done:
	SDL_UnlockMutex(queue->lock);
	return added;
}

int NP2_WaitQueue_Append(NP2_WaitQueue_t *queue, void *ptr) {
	Value value;
	value.ptr = ptr;
	return queue->type != INTEGER_RING && append(queue, value);
}

int NP2_WaitQueue_RingInt_Append(NP2_WaitQueue_t *queue, int number) {
	Value value;
	value.number = number;
	return queue->type == INTEGER_RING && append(queue, value);
}

/* Called with the queue locked, or during destruction after all users exit. */
static Value pop(NP2_WaitQueue_t *queue) {
	Value value;
	if (queue->type == POINTER_LIST) {
		Node *node = queue->first;
		value = node->value;
		queue->first = node->next;
		if (!queue->first)
			queue->last = NULL;
		free(node);
	} else {
		value = queue->ring[queue->head];
		queue->head = (queue->head + 1) % queue->capacity;
	}
	queue->count--;
	return value;
}

static int shift(NP2_WaitQueue_t *queue, void **ptr, int *number, int wait) {
	Value value;
	if (queue->type == INTEGER_RING ? !number : !ptr)
		return 0;
	SDL_LockMutex(queue->lock);
	while (wait && !queue->closed && !queue->count)
		SDL_WaitCondition(queue->ready, queue->lock);
	if (!queue->count) {
		SDL_UnlockMutex(queue->lock);
		return 0;
	}
	value = pop(queue);
	SDL_UnlockMutex(queue->lock);
	if (number)
		*number = value.number;
	else
		*ptr = value.ptr;
	return 1;
}

int NP2_WaitQueue_Shift(NP2_WaitQueue_t *queue, void **ptr) { return shift(queue, ptr, NULL, 0); }

int NP2_WaitQueue_Shift_Wait(NP2_WaitQueue_t *queue, void **ptr) {
	return shift(queue, ptr, NULL, 1);
}

int NP2_WaitQueue_RingInt_Shift(NP2_WaitQueue_t *queue, int *number) {
	return shift(queue, NULL, number, 0);
}

int NP2_WaitQueue_RingInt_Shift_Wait(NP2_WaitQueue_t *queue, int *number) {
	return shift(queue, NULL, number, 1);
}

void NP2_WaitQueue_Destroy(NP2_WaitQueue_t *queue) {
	if (!queue)
		return;
	if (queue->type != INTEGER_RING) {
		while (queue->count)
			free(pop(queue).ptr);
	}
	if (queue->ready)
		SDL_DestroyCondition(queue->ready);
	if (queue->lock)
		SDL_DestroyMutex(queue->lock);
	free(queue->ring);
	free(queue);
}
