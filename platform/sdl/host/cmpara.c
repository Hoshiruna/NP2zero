#include <compiler.h>
#include "commng.h"

/* The port can reset independently of the desktop. Keep the job until the
	user saves, prints or discards it, or the session ends. */
enum
{
	PRINT_LIMIT = 64 * 1024 * 1024
};
static UINT8* buffer;
static UINT capacity;
static UINT length;
static bool overflowed;

UINT cmpara_write(COMMNG self, UINT8 data)
{
	(void)self;
	if(overflowed) {
		return 0;
	}
	if(length == capacity) {
		UINT next = capacity ? capacity * 2 : 4096;
		UINT8* grown = next <= PRINT_LIMIT ? SDL_realloc(buffer, next) : NULL;
		if(!grown) {
			overflowed = true;
			return 0;
		}
		buffer = grown;
		capacity = next;
	}
	buffer[length++] = data;
	return 1;
}

int32_t cmpara_job(const uint8_t** data, int32_t* overflow)
{
	if(data) {
		*data = buffer;
	}
	if(overflow) {
		*overflow = overflowed;
	}
	return (int32_t)length;
}

void cmpara_clear(void)
{
	SDL_free(buffer);
	buffer = NULL;
	capacity = 0;
	length = 0;
	overflowed = false;
}
