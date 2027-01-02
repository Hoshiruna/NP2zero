// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

	typedef struct ymfm_opl3 ymfm_opl3;

	ymfm_opl3* ymfm_opl3_create(void);
	void ymfm_opl3_destroy(ymfm_opl3* chip);
	void ymfm_opl3_reset(ymfm_opl3* chip);
	uint32_t ymfm_opl3_sample_rate(ymfm_opl3* chip, uint32_t clock);
	void ymfm_opl3_write(ymfm_opl3* chip, uint32_t port, uint8_t value);
	uint8_t ymfm_opl3_read(ymfm_opl3* chip, uint32_t port);
	uint8_t ymfm_opl3_read_status(ymfm_opl3* chip);

	// A nonzero result means the block contains audio. Each returned frame has
	// four channels and remains valid until the next generation or destruction.
	int ymfm_opl3_generate(ymfm_opl3* chip, uint32_t count);
	const int32_t* ymfm_opl3_frame(const ymfm_opl3* chip, uint32_t index);

	// Snapshot bytes belong to the chip until the next save, restore or destruction.
	size_t ymfm_opl3_save(ymfm_opl3* chip, const uint8_t** data);
	int ymfm_opl3_restore(ymfm_opl3* chip, const uint8_t* data, size_t size);

#ifdef __cplusplus
}
#endif
