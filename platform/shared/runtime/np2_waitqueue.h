/* === NP2 threading library === (c) 2019 AZO */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

typedef struct NP2_WaitQueue NP2_WaitQueue_t;

/* A full ring rejects the new item. A successful append transfers ownership
   of a malloc-allocated pointer to the queue until a consumer removes it. */
NP2_WaitQueue_t *NP2_WaitQueue_Ring_Create(unsigned capacity);
NP2_WaitQueue_t *NP2_WaitQueue_RingInt_Create(unsigned capacity);
NP2_WaitQueue_t *NP2_WaitQueue_List_Create(void);
int NP2_WaitQueue_Append(NP2_WaitQueue_t *queue, void *value);
int NP2_WaitQueue_RingInt_Append(NP2_WaitQueue_t *queue, int value);

/* Return nonzero for an item, including a null pointer or a zero integer. */
int NP2_WaitQueue_Shift(NP2_WaitQueue_t *queue, void **value);
int NP2_WaitQueue_Shift_Wait(NP2_WaitQueue_t *queue, void **value);
int NP2_WaitQueue_RingInt_Shift(NP2_WaitQueue_t *queue, int *value);
int NP2_WaitQueue_RingInt_Shift_Wait(NP2_WaitQueue_t *queue, int *value);

/* Close wakes all consumers and lets them drain queued items. Join every
   user before destroying the queue and any pointers still in it. */
void NP2_WaitQueue_Close(NP2_WaitQueue_t *queue);
void NP2_WaitQueue_Destroy(NP2_WaitQueue_t *queue);

#ifdef __cplusplus
}
#endif
