#include <compiler.h>
#include "np2.h"
#include "host_internal.h"
#include "midi_input.h"

#if defined(_WIN32)
	#include <mmsystem.h>

enum
{
	INPUT_CAPACITY = 65536,
	MIDI_BLOCKS = 4,
	BLOCK_SIZE = 2048
};

struct MidiInput
{
	HMIDIIN handle;
	CRITICAL_SECTION lock;
	UINT head;
	UINT count;
	UINT ready;
	UINT prepared;
	UINT8 bytes[INPUT_CAPACITY];
	MIDIHDR headers[MIDI_BLOCKS];
	char blocks[MIDI_BLOCKS][BLOCK_SIZE];
};

static bool input_name(UINT id, char* name)
{
	MIDIINCAPSW caps;
	return midiInGetDevCapsW(id, &caps, sizeof(caps)) == MMSYSERR_NOERROR &&
		WideCharToMultiByte(CP_UTF8, 0, caps.szPname, -1, name, MAX_PATH, NULL, NULL) > 1;
}

void np2_sdl_list_midi_inputs(NP2HostVisitor visit)
{
	char name[MAX_PATH];
	UINT count = midiInGetNumDevs();
	for(UINT i = 0; i < count; ++i) {
		if(input_name(i, name)) {
			visit(name, name);
		}
	}
}

static UINT short_length(UINT8 status)
{
	if(status < 0x80) {
		return 0;
	}
	if(status < 0xf0) {
		return (status & 0xe0) == 0xc0 ? 2 : 3;
	}
	switch(status) {
		case 0xf0:
			return 0;
		case 0xf1:
		case 0xf3:
			return 2;
		case 0xf2:
			return 3;
		default:
			return 1;
	}
}

/* WinMM owns the callback thread. Only copy bytes and mark returned buffers here. */
static void CALLBACK receive_midi(HMIDIIN handle, UINT message, DWORD_PTR context, DWORD_PTR value, DWORD_PTR timestamp)
{
	MidiInput* input = (MidiInput*)context;
	MIDIHDR* header = NULL;
	UINT8 packed[3];
	const UINT8* bytes;
	UINT length;
	(void)handle;
	(void)timestamp;
	if(message == MIM_DATA || message == MIM_MOREDATA) {
		packed[0] = (UINT8)value;
		packed[1] = (UINT8)(value >> 8);
		packed[2] = (UINT8)(value >> 16);
		bytes = packed;
		length = short_length(packed[0]);
	} else if(message == MIM_LONGDATA || message == MIM_LONGERROR) {
		header = (MIDIHDR*)value;
		bytes = (const UINT8*)header->lpData;
		length = message == MIM_LONGDATA ? header->dwBytesRecorded : 0;
	} else {
		return;
	}
	EnterCriticalSection(&input->lock);
	if(length <= INPUT_CAPACITY - input->count) {
		UINT tail = (input->head + input->count) % INPUT_CAPACITY;
		UINT first = MIN(length, INPUT_CAPACITY - tail);
		memcpy(input->bytes + tail, bytes, first);
		memcpy(input->bytes, bytes + first, length - first);
		input->count += length;
	}
	if(header) {
		input->ready |= 1U << header->dwUser;
	}
	LeaveCriticalSection(&input->lock);
}

void midi_input_close(MidiInput* input)
{
	if(!input) {
		return;
	}
	if(input->handle) {
		midiInStop(input->handle);
		midiInReset(input->handle);
		for(UINT i = 0; i < input->prepared; ++i) {
			midiInUnprepareHeader(input->handle, &input->headers[i], sizeof(MIDIHDR));
		}
		if(midiInClose(input->handle) != MMSYSERR_NOERROR) {
			/* The driver may still have a reference to the callback context. */
			SDL_LogWarn(SDL_LOG_CATEGORY_AUDIO, "Could not close the MIDI input device.");
			return;
		}
	}
	DeleteCriticalSection(&input->lock);
	SDL_free(input);
}

static MidiInput* open_input(const char* selection)
{
	UINT count = midiInGetNumDevs();
	UINT id = count;
	char name[MAX_PATH];
	for(UINT i = 0; i < count; ++i) {
		if(input_name(i, name) && !strcmp(name, selection)) {
			if(id != count) {
				return NULL;
			}
			id = i;
		}
	}
	if(id == count) {
		return NULL;
	}
	MidiInput* input = SDL_calloc(1, sizeof(*input));
	if(!input) {
		return NULL;
	}
	InitializeCriticalSection(&input->lock);
	if(midiInOpen(&input->handle, id, (DWORD_PTR)receive_midi, (DWORD_PTR)input, CALLBACK_FUNCTION) != MMSYSERR_NOERROR) {
		midi_input_close(input);
		return NULL;
	}
	for(UINT i = 0; i < MIDI_BLOCKS; ++i) {
		MIDIHDR* h = &input->headers[i];
		h->lpData = input->blocks[i];
		h->dwBufferLength = BLOCK_SIZE;
		h->dwUser = i;
		if(midiInPrepareHeader(input->handle, h, sizeof(*h)) != MMSYSERR_NOERROR) {
			midi_input_close(input);
			return NULL;
		}
		input->prepared++;
		if(midiInAddBuffer(input->handle, h, sizeof(*h)) != MMSYSERR_NOERROR) {
			midi_input_close(input);
			return NULL;
		}
	}
	if(midiInStart(input->handle) != MMSYSERR_NOERROR) {
		midi_input_close(input);
		return NULL;
	}
	return input;
}

UINT midi_input_read(MidiInput* input, UINT8* data)
{
	if(!input) {
		return 0;
	}
	EnterCriticalSection(&input->lock);
	UINT ready = input->ready;
	input->ready = 0;
	UINT received = input->count != 0;
	if(received) {
		*data = input->bytes[input->head];
		input->head = (input->head + 1) % INPUT_CAPACITY;
		input->count--;
	}
	LeaveCriticalSection(&input->lock);
	/* Never call a WinMM function while holding the callback lock. */
	for(UINT i = 0; ready && i < MIDI_BLOCKS; ++i) {
		if(ready & (1U << i)) {
			MIDIHDR* h = &input->headers[i];
			h->dwBytesRecorded = 0;
			if(midiInAddBuffer(input->handle, h, sizeof(*h)) != MMSYSERR_NOERROR) {
				SDL_LogWarn(SDL_LOG_CATEGORY_AUDIO, "Could not requeue a MIDI input buffer.");
			}
		}
	}
	return received;
}

#else
	#include <dirent.h>
	#include <fcntl.h>
	#include <sys/stat.h>
	#include <unistd.h>

struct MidiInput
{
	int fd;
	UINT pos;
	UINT count;
	UINT8 bytes[1024];
};

static bool midi_path(const char* path)
{
	const char* digits = "0123456789";
	if(!strncmp(path, "/dev/midi", 9)) {
		path += 9;
		return path[strspn(path, digits)] == '\0';
	}
	if(strncmp(path, "/dev/snd/midiC", 14)) {
		return false;
	}
	path += 14;
	size_t card = strspn(path, digits);
	if(!card || path[card] != 'D') {
		return false;
	}
	path += card + 1;
	return *path && path[strspn(path, digits)] == '\0';
}

void np2_sdl_list_midi_inputs(NP2HostVisitor visit)
{
	const char* folders[] = { "/dev/snd", "/dev" };
	for(UINT i = 0; i < NELEMENTS(folders); ++i) {
		DIR* dir = opendir(folders[i]);
		if(!dir) {
			continue;
		}
		struct dirent* entry;
		while((entry = readdir(dir)) != NULL) {
			char path[MAX_PATH];
			int n = SDL_snprintf(path, sizeof(path), "%s/%s", folders[i], entry->d_name);
			if(n > 0 && n < MAX_PATH && midi_path(path)) {
				visit(path, path);
			}
		}
		closedir(dir);
	}
}

static MidiInput* open_input(const char* path)
{
	struct stat info;
	if(!midi_path(path) || lstat(path, &info) != 0 || !S_ISCHR(info.st_mode)) {
		return NULL;
	}
	int fd = open(path, O_RDONLY | O_NONBLOCK | O_NOFOLLOW);
	if(fd < 0) {
		return NULL;
	}
	MidiInput* input = SDL_calloc(1, sizeof(*input));
	if(input) {
		input->fd = fd;
	} else {
		close(fd);
	}
	return input;
}

UINT midi_input_read(MidiInput* input, UINT8* data)
{
	if(!input) {
		return 0;
	}
	if(input->pos == input->count) {
		ssize_t size = read(input->fd, input->bytes, sizeof(input->bytes));
		if(size <= 0) {
			return 0;
		}
		input->pos = 0;
		input->count = (UINT)size;
	}
	*data = input->bytes[input->pos++];
	return 1;
}

void midi_input_close(MidiInput* input)
{
	if(input) {
		close(input->fd);
		SDL_free(input);
	}
}
#endif

MidiInput* midi_input_open(UINT device, const char* selection)
{
	if(!selection || !*selection) {
		return NULL;
	}
	if(!milstr_cmp(selection, cmmidi_midiin_device)) {
		selection = np2oscfg.MIDIDEV[1];
#if defined(SUPPORT_SMPU98)
		if(device == COMCREATE_SMPU98_A) {
			selection = np2oscfg.MIDIDEVA[1];
		} else if(device == COMCREATE_SMPU98_B) {
			selection = np2oscfg.MIDIDEVB[1];
		}
#endif
		if(!*selection) {
			return NULL;
		}
	}
	MidiInput* input = open_input(selection);
	if(!input) {
		SDL_LogWarn(SDL_LOG_CATEGORY_AUDIO, "MIDI input unavailable: %s", selection);
	}
	return input;
}
