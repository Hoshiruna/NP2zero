#pragma once

#ifdef USE_MAME_BSD

	#include <ymfm/ymfm_c.h>

	#ifdef __cplusplus
extern "C"
{
	#endif

	/* Import the legacy OPL3 register state. Return the number of bytes consumed. */
	int YMF262FlagLoad_NP2REV97(ymfm_opl3* chip, const void* srcbuf, int size);

	#ifdef __cplusplus
}
	#endif

#endif
