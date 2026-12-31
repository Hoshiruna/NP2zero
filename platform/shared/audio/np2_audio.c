#include "np2_audio.h"
#include <SDL3/SDL_audio.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_mutex.h>
#include <SDL3/SDL_timer.h>

/* Reuse the emulator's embedded WAVs in both desktop frontends. */
typedef Uint8 UINT8;
#include "../../../src/storage/fdd/fdd_mtr.res"
#include "../../../src/video/wab/wab_rly.res"

typedef struct {
	Sint16 *samples;
	int count;
	int cursor;
	bool loop;
} Effect;

static struct {
	SDL_Mutex *lock;
	bool initialized;
	char error[3072];
	char preference[2048];
	SDL_AudioDeviceID device;
	SDL_AudioStream *stream;
	SDL_AudioSpec spec;
	Uint64 next_check;
	int capacity;
	int prefill;
	bool running;
	bool playing;
	bool reverse;
	unsigned mute;
	Sint16 *mix;
	unsigned frames;
	Effect effects[SOUND_MAXPCM];
} output;

static void disconnect(void) {
	if (output.stream)
		SDL_DestroyAudioStream(output.stream);
	output.stream = NULL;
	output.running = false;
	output.device = 0;
}

static void playback_error(const char *reason) {
	SDL_snprintf(output.error, sizeof(output.error),
	             "Audio output unavailable (%s).\n%s\n"
	             "Check the device or select another output, then reset.",
	             output.preference[0] ? output.preference : "system default", reason);
	SDL_Log("%s", output.error);
	disconnect();
}

static bool init_audio(void) {
	if (!output.initialized) {
		output.initialized = SDL_InitSubSystem(SDL_INIT_AUDIO);
		if (!output.initialized)
			playback_error(SDL_GetError());
	}
	return output.initialized;
}

void np2_audio_init(void) {
	output.lock = SDL_CreateMutex();
	if (!output.lock)
		playback_error(SDL_GetError());
}

void np2_audio_devices(NP2DeviceVisitor visit, void *context) {
	int count = 0;
	if (!output.lock || !visit)
		return;
	SDL_LockMutex(output.lock);
	if (init_audio()) {
		SDL_AudioDeviceID *ids = SDL_GetAudioPlaybackDevices(&count);
		if (!ids || !count)
			playback_error(ids ? "No playback devices found." : SDL_GetError());
		for (int i = 0; ids && i < count; i++) {
			const char *name = SDL_GetAudioDeviceName(ids[i]);
			if (name)
				visit(name, context);
		}
		SDL_free(ids);
	}
	SDL_UnlockMutex(output.lock);
}

/* Only an empty preference may follow the system default. A saved device
   name must match exactly one physical endpoint, even after hotplug. */
static SDL_AudioDeviceID preferred_device(void) {
	int count = 0;
	SDL_AudioDeviceID *ids = SDL_GetAudioPlaybackDevices(&count);
	if (!ids) {
		playback_error(SDL_GetError());
		return 0;
	}

	SDL_AudioDeviceID match = 0;
	if (!output.preference[0]) {
		if (count > 0)
			match = SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK;
	} else {
		for (int i = 0; i < count; i++) {
			const char *name = SDL_GetAudioDeviceName(ids[i]);
			if (name && SDL_strcmp(name, output.preference) == 0) {
				if (match) {
					SDL_free(ids);
					playback_error("Multiple devices have this name.");
					return 0;
				}
				match = ids[i];
			}
		}
	}
	SDL_free(ids);
	if (!match)
		playback_error("The playback device is not connected.");
	return match;
}

/* The UI consumes each error once, outside the mixer and its locks. */
int np2_audio_take_error(char *message, unsigned size) {
	if (output.lock)
		SDL_LockMutex(output.lock);
	if (output.stream && SDL_GetTicks() >= output.next_check) {
		output.next_check = SDL_GetTicks() + 250;
		SDL_AudioDeviceID id = preferred_device();
		if (id && id != output.device)
			playback_error("The selected device was disconnected.");
	}
	int pending = output.error[0] != '\0';
	if (pending) {
		SDL_strlcpy(message, output.error, size);
		output.error[0] = '\0';
	}
	if (output.lock)
		SDL_UnlockMutex(output.lock);
	return pending;
}

void np2_audio_select(const char *name) {
	if (!output.lock)
		return;
	SDL_LockMutex(output.lock);
	SDL_strlcpy(output.preference, name ? name : "", sizeof(output.preference));
	disconnect();
	SDL_UnlockMutex(output.lock);
}

static bool connect_output(void) {
	if (!init_audio())
		return false;
	output.device = preferred_device();
	if (!output.device)
		return false;
	output.stream = SDL_OpenAudioDeviceStream(output.device, &output.spec, NULL, NULL);
	if (!output.stream) {
		playback_error(SDL_GetError());
		return false;
	}
	output.next_check = SDL_GetTicks() + 250;
	return true;
}

static void load_effect(unsigned index, const Uint8 *data, int size) {
	SDL_AudioSpec source;
	Uint8 *wav = NULL, *converted = NULL;
	Uint32 length;
	int bytes;
	SDL_IOStream *file = SDL_IOFromConstMem(data, size);
	if (file && SDL_LoadWAV_IO(file, true, &source, &wav, &length)) {
		if (SDL_ConvertAudioSamples(&source, wav, (int)length, &output.spec, &converted, &bytes)) {
			Effect *effect = &output.effects[index];
			effect->samples = (Sint16 *)converted;
			effect->count = bytes / (int)sizeof(Sint16);
			effect->cursor = effect->count;
		}
		SDL_free(wav);
	}
	if (!converted)
		SDL_Log("Cannot decode sound effect %u: %s", index, SDL_GetError());
}

unsigned np2_audio_open(unsigned rate, unsigned latency_ms) {
	unsigned frames = (rate + 199) / 200;
	if (!output.lock)
		return 0;
	np2_audio_close();
	SDL_LockMutex(output.lock);
	output.spec.freq = (int)rate;
	output.spec.format = SDL_AUDIO_S16;
	output.spec.channels = 2;
	output.error[0] = '\0';
	if (!connect_output()) {
		SDL_UnlockMutex(output.lock);
		return 0;
	}
	output.frames = frames;
	output.mix = SDL_malloc(frames * 2 * sizeof(Sint16));
	if (!output.mix) {
		playback_error("Cannot allocate the audio buffer.");
		SDL_UnlockMutex(output.lock);
		return 0;
	}
	/* SDL reports queue lengths in bytes. Prime four 5 ms blocks before play. */
	const int frame_bytes = 2 * sizeof(Sint16);
	output.capacity = (int)(rate * SDL_clamp(latency_ms, 40u, 1000u) / 1000) * frame_bytes;
	output.prefill = (int)frames * 4 * frame_bytes;
	load_effect(SOUND_PCMSEEK, fddseek, sizeof(fddseek));
	load_effect(SOUND_PCMSEEK1, fddseek1, sizeof(fddseek1));
	load_effect(SOUND_RELAY1, relay1, sizeof(relay1));
	SDL_UnlockMutex(output.lock);
	return frames;
}

void np2_audio_close(void) {
	if (!output.lock)
		return;
	SDL_LockMutex(output.lock);
	disconnect();
	output.playing = false;
	SDL_free(output.mix);
	output.mix = NULL;
	for (int i = 0; i < SOUND_MAXPCM; i++)
		SDL_free(output.effects[i].samples);
	SDL_zero(output.effects);
	SDL_UnlockMutex(output.lock);
}

void np2_audio_quit(void) {
	np2_audio_close();
	if (output.initialized)
		SDL_QuitSubSystem(SDL_INIT_AUDIO);
	if (output.lock)
		SDL_DestroyMutex(output.lock);
	SDL_zero(output);
}

static void clear_queue(void) {
	if (output.stream &&
	    (!SDL_PauseAudioStreamDevice(output.stream) || !SDL_ClearAudioStream(output.stream)))
		playback_error(SDL_GetError());
	output.running = false;
	for (int i = 0; i < SOUND_MAXPCM; i++)
		output.effects[i].cursor = output.effects[i].count;
}

void np2_audio_reset(void) {
	if (!output.lock)
		return;
	SDL_LockMutex(output.lock);
	clear_queue();
	SDL_UnlockMutex(output.lock);
}

void np2_audio_play(int enabled) {
	if (!output.lock)
		return;
	SDL_LockMutex(output.lock);
	output.playing = enabled != 0;
	if (!enabled)
		clear_queue();
	SDL_UnlockMutex(output.lock);
}

void np2_audio_mute(unsigned reason, int muted) {
	if (!output.lock)
		return;
	SDL_LockMutex(output.lock);
	if (muted) {
		output.mute |= reason;
		clear_queue();
	} else {
		output.mute &= ~reason;
	}
	SDL_UnlockMutex(output.lock);
}

void np2_audio_reverse(int reverse) {
	if (!output.lock)
		return;
	SDL_LockMutex(output.lock);
	output.reverse = reverse != 0;
	SDL_UnlockMutex(output.lock);
}

int np2_audio_trigger(unsigned index, int loop) {
	if (!output.lock || index >= SOUND_MAXPCM)
		return 0;
	SDL_LockMutex(output.lock);
	Effect *effect = &output.effects[index];
	bool play = output.playing && !output.mute && effect->count > 0;
	if (play) {
		effect->cursor = 0;
		effect->loop = loop != 0;
	}
	SDL_UnlockMutex(output.lock);
	return play;
}

void np2_audio_stop_effect(unsigned index) {
	if (!output.lock || index >= SOUND_MAXPCM)
		return;
	SDL_LockMutex(output.lock);
	output.effects[index].cursor = output.effects[index].count;
	SDL_UnlockMutex(output.lock);
}

static int next_sample(Effect *effect, int gain) {
	if (effect->cursor >= effect->count)
		return 0;
	int sample = effect->samples[effect->cursor++];
	if (effect->cursor == effect->count && effect->loop)
		effect->cursor = 0;
	return sample * gain / 10000;
}

static void enqueue(int bytes) {
	if (!output.stream)
		return;
	int queued = SDL_GetAudioStreamQueued(output.stream);
	if (queued < 0)
		goto failed;
	if (queued + bytes > output.capacity)
		return;
	if (!SDL_PutAudioStreamData(output.stream, output.mix, bytes))
		goto failed;
	if (!output.running && queued + bytes >= output.prefill) {
		if (!SDL_ResumeAudioStreamDevice(output.stream))
			goto failed;
		output.running = true;
	}
	return;
failed:
	playback_error(SDL_GetError());
}

void np2_audio_write(const int32_t *pcm, unsigned frames, unsigned hardware, unsigned floppy,
                     unsigned relay) {
	if (!output.lock)
		return;
	SDL_LockMutex(output.lock);
	if (output.stream && output.playing && !output.mute && frames <= output.frames) {
		int level = (int)SDL_min(hardware, 100u);
		int seek_gain = level * (int)SDL_min(floppy, 200u);
		int relay_gain = level * (int)SDL_min(relay, 200u);
		for (unsigned i = 0; i < frames * 2; i++) {
			int sample = SDL_clamp(pcm[i ^ output.reverse], -32768, 32767);
			sample += next_sample(&output.effects[SOUND_PCMSEEK], seek_gain);
			sample += next_sample(&output.effects[SOUND_PCMSEEK1], seek_gain);
			sample += next_sample(&output.effects[SOUND_RELAY1], relay_gain);
			output.mix[i] = (Sint16)SDL_clamp(sample, -32768, 32767);
		}
		enqueue((int)(frames * 2 * sizeof(Sint16)));
	}
	SDL_UnlockMutex(output.lock);
}
