// SPDX-License-Identifier: BSD-3-Clause
#include "ymfm_c.h"
#include "ymfm_opl.h"

#include <vector>

struct ymfm_opl3 : ymfm::ymfm_interface
{
	ymfm::ymf262 device { *this };
	std::vector<ymfm::ymf262::output_data> output;
	std::vector<uint8_t> state;
};

static_assert(ymfm::ymf262::OUTPUTS == 4, "The OPL3 C API exposes four channels");

ymfm_opl3* ymfm_opl3_create(void)
{
	try {
		return new ymfm_opl3();
	} catch(...) {
		return nullptr;
	}
}

void ymfm_opl3_destroy(ymfm_opl3* chip)
{
	delete chip;
}

void ymfm_opl3_reset(ymfm_opl3* chip)
{
	chip->device.reset();
}

uint32_t ymfm_opl3_sample_rate(ymfm_opl3* chip, uint32_t clock)
{
	return chip->device.sample_rate(clock);
}

void ymfm_opl3_write(ymfm_opl3* chip, uint32_t port, uint8_t value)
{
	chip->device.write(port, value);
}

uint8_t ymfm_opl3_read(ymfm_opl3* chip, uint32_t port)
{
	return chip->device.read(port);
}

uint8_t ymfm_opl3_read_status(ymfm_opl3* chip)
{
	return chip->device.read_status();
}

int ymfm_opl3_generate(ymfm_opl3* chip, uint32_t count)
{
	try {
		if(count > chip->output.size()) {
			chip->output.resize(count);
		}
	} catch(...) {
		return 0;
	}

	int32_t active = 0;
	chip->device.generate(chip->output.data(), count, &active);
	return active != 0;
}

const int32_t* ymfm_opl3_frame(const ymfm_opl3* chip, uint32_t index)
{
	return chip->output[index].data;
}

size_t ymfm_opl3_save(ymfm_opl3* chip, const uint8_t** data)
{
	try {
		ymfm::ymfm_saved_state writer(chip->state, true);
		chip->device.save_restore(writer);
		*data = chip->state.data();
		return chip->state.size();
	} catch(...) {
		return 0;
	}
}

int ymfm_opl3_restore(ymfm_opl3* chip, const uint8_t* data, size_t size)
{
	try {
		chip->state.assign(data, data + size);
		ymfm::ymfm_saved_state reader(chip->state, false);
		chip->device.save_restore(reader);
		return 1;
	} catch(...) {
		return 0;
	}
}
