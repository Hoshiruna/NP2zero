/* === NP2 threading library === (c) 2019 AZO */
#include "../../../platform/shared/runtime/np2_tickcount.h"
#include <inttypes.h>
#include <stdio.h>

int main(void) {
	int64_t frequency, elapsed;
	uint64_t start;
	NP2_TickCount_Initialize();
	frequency = NP2_TickCount_GetFrequency();
	start = NP2_TickCount_Milliseconds();
	NP2_Sleep_ms(10);
	elapsed = NP2_TickCount_GetCountFromInit();
	printf("Frequency: %" PRId64 " Hz\n", frequency);
	printf("Elapsed: %" PRId64 " ticks\n", elapsed);
	return frequency <= 0 || elapsed <= 0 || NP2_TickCount_Milliseconds() <= start;
}
