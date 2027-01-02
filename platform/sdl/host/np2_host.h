#pragma once

#include <stdint.h>

#if defined(NP2_HOST_SHARED)
#if defined(_WIN32)
#define NP2_HOST_API __declspec(dllexport)
#else
#define NP2_HOST_API __attribute__((visibility("default")))
#endif
#else
#define NP2_HOST_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

enum { NP2_HOST_ERROR = -1, NP2_HOST_OK = 0, NP2_HOST_WAIT = 1, NP2_HOST_EXIT = 2 };

/* Query on the main thread while closed or paused. When paused pass NULL
   to read live settings without reloading the INI file. Copy both UTF-8 strings
   inside the callback. Do not call other host functions from the callback. */
typedef void (*NP2HostVisitor)(const char *key, const char *value);
enum
{
	NP2_HOST_PLAYBACK = 0,
	NP2_HOST_JOYSTICK = 1,
	NP2_HOST_MIDI_OUTPUT = 2,
	NP2_HOST_MIDI_MODULE = 3,
	NP2_HOST_MIDI_INPUT = 4
};
NP2_HOST_API int32_t np2_host_read_settings(const char *config_utf8, NP2HostVisitor visit);
/* Keys are playback names, decimal joystick indices, or MIDI configuration strings. */
NP2_HOST_API int32_t np2_host_list_devices(int32_t kind, NP2HostVisitor visit);

/* Call on the main thread, one machine at a time. A null configuration
   selects the desktop defaults. An explicit path must name a readable file. */
NP2_HOST_API int32_t np2_host_open(const char *config_utf8);

/* Windows only. The caller owns the child HWND until after close. */
NP2_HOST_API int32_t np2_host_open_embedded(const char *config_utf8, void *child_hwnd);

/* Replace the guest font while paused. A failed load preserves the current glyphs. */
NP2_HOST_API int32_t np2_host_set_font(const char* path_utf8);

enum
{
	NP2_EXPORT_BMP = 1,
	NP2_EXPORT_TXT = 2,
	NP2_EXPORT_S98 = 3,
	NP2_EXPORT_WAV = 4
};
/* Export to a private temporary file while paused. BMP and TXT finish immediately.
	S98 and WAV are mutually exclusive. Stop before closing to check the final write. */
NP2_HOST_API int32_t np2_host_export(int32_t kind, const char* temp_utf8);
NP2_HOST_API int32_t np2_host_stop_recording(void);

enum
{
	NP2_SCREEN_PC98 = 0,
	NP2_SCREEN_WAB = 1,
	NP2_SCREEN_TEXT = 2
};
/* While paused, pass NULL for data to query the byte count, then supply that many bytes.
	Images are top-down BGRA with no row padding. Text is Shift-JIS with CRLF, no terminator
	and zero image dimensions. Returns the byte count or NP2_HOST_ERROR. */
NP2_HOST_API int32_t np2_host_copy_screen(int32_t source, uint8_t* data, int32_t capacity, int32_t* width,
	int32_t* height);

enum
{
	NP2_HOST_DISK_CHANGED = 3
};
/* Write a private temporary file while paused or after a clean EXIT, before close.
	Load only trusted states while paused. On DISK_CHANGED, copy np2_host_error()
	and ask the user before retrying with allow_disk_changes set. */
NP2_HOST_API int32_t np2_host_save_state(const char* temp_utf8);
NP2_HOST_API int32_t np2_host_load_state(const char* path_utf8, int32_t allow_disk_changes);

/* Standalone writer. A worker may call it with a private empty temporary file.
	Return the expected byte count, 0 on error, -1 for an invalid path, -2 for
	an invalid D88 label. Return nonzero from notify to cancel a long write. */
typedef int (*NP2DiskProgress)(int percent);
NP2_HOST_API int64_t np2_host_create_disk(const char* temp_utf8, const char* format, int32_t size_mb, int32_t density,
	const char* label_utf8, int32_t blank, int32_t expanding, NP2DiskProgress notify);

/* Drives 0 through 3. A borrowed UTF-8 path is empty for an empty drive, NULL
	for an unavailable drive. Change media while paused. NULL ejects.
	A rejected image returns ERROR without stopping the session. */
NP2_HOST_API const char* np2_host_floppy_path(int32_t drive);
NP2_HOST_API int32_t np2_host_set_floppy(int32_t drive, const char* path_utf8);

/* Fixed disks use controller addresses 0..3 (IDE), 0..1 (SASI) and
	0x20..0x23 (SCSI). The query returns the slot kind and two borrowed
	UTF-8 paths. An empty path means no image. Copy both before the next call. */
enum
{
	NP2_DISK_ABSENT = 0,
	NP2_DISK_IDE = 1,
	NP2_DISK_SASI = 2,
	NP2_DISK_SCSI = 3,
	NP2_DISK_CDROM = 4,
	NP2_DISK_DISABLED = 5
};
NP2_HOST_API int32_t np2_host_hard_disk(int32_t drive, const char** configured, const char** mounted);
/* While paused, stage a local image or NULL to detach at the next reset.
	Rejected changes leave the current session and disk selection intact. */
NP2_HOST_API int32_t np2_host_set_hard_disk(int32_t drive, const char* path_utf8);

/* Change an IDE CD-ROM while paused. NULL ejects or cancels a pending
	replacement. During a swap, np2_host_hard_disk returns the requested
	path in configured and NULL in mounted until guest time advances. */
NP2_HOST_API int32_t np2_host_set_cdrom(int32_t drive, const char* path_utf8);

/* Session-only changes, valid while running or paused. Zero restores the
	configured CPU multiplier. Selecting 1..65535 percent turns off No wait. */
NP2_HOST_API int32_t np2_host_get_speed(int32_t* multiplier, uint32_t* percent);
NP2_HOST_API int32_t np2_host_set_cpu_multiplier(int32_t multiplier);
NP2_HOST_API int32_t np2_host_set_emulation_speed(int32_t percent);
NP2_HOST_API int32_t np2_host_set_cpu_timing(int32_t catch_up, int32_t dynamic_cpu, int32_t priority);
/* Unsigned deltas of these counters give cycles and rendered frames. */
NP2_HOST_API int32_t np2_host_get_clock_status(uint64_t* cycles, uint32_t* draws, int32_t* dynamic_cpu);
/* Queue length is -1 when unavailable. Counts are cumulative for the session. */
NP2_HOST_API int32_t np2_host_get_audio_status(int32_t* queued_ms, uint32_t* underruns, uint32_t* dropped_blocks);

/* Pause before accessing the calendar. Date and time are decimal YYYYMMDD and HHMMSS.
	The virtual clock offset is in seconds relative to local time. */
NP2_HOST_API int32_t np2_host_get_calendar(int32_t* real, int32_t* date, int32_t* time, int64_t* offset);
NP2_HOST_API int32_t np2_host_set_calendar(int32_t real, int32_t date, int32_t time);

/* Embedded fullscreen is applied to the outer window by the caller.
   Rotation is 0 (normal), 1 (left), or 2 (right). Frame interval is 0..255. */
NP2_HOST_API int32_t np2_host_set_video_mode(int32_t fullscreen, int32_t rotation);
/* Unrotated guest pixels and SDL window focus. For embedded video the parent
	tracks its own activation and applies the scale to its client area. */
NP2_HOST_API int32_t np2_host_get_window(int32_t* width, int32_t* height, int32_t* focused);
NP2_HOST_API int32_t np2_host_set_window_scale(int32_t eighths);
NP2_HOST_API int32_t np2_host_mute_background(int32_t muted);
enum
{
	NP2_PANEL_OFF = 0,
	NP2_PANEL_FM = 1,
	NP2_PANEL_MIDI = 2,
	NP2_PANEL_KEYBOARD = 3,
	NP2_PANEL_MEMORY = 4
};
/* Query with NULL pixels, then supply width * height * 4 bytes of top-down BGRA.
	WAIT means the existing image is unchanged. OFF stops only the note monitor. */
NP2_HOST_API int32_t np2_host_draw_panel(int32_t kind, uint8_t* pixels, int32_t capacity, int32_t* width,
	int32_t* height);
/* Coordinates are in the keyboard bitmap. A negative x releases the held key. */
NP2_HOST_API int32_t np2_host_soft_key(int32_t x, int32_t y);
/* Bits 0..3 identify floppy drives. Bit 4 reports hard disk or CD access. */
NP2_HOST_API uint32_t np2_host_take_activity(void);
/* Guest display timing and scanline palette changes. Both flags are session-only. */
NP2_HOST_API int32_t np2_host_set_display_timing(int32_t display_sync, int32_t real_palettes);
/* While paused, select a zero-based profile. Pass 3 profiles x 3 filters x 8 values in INI order. */
NP2_HOST_API int32_t np2_host_set_video_filter(int32_t enabled, int32_t profile, const uint32_t* values, int32_t count);
NP2_HOST_API int32_t np2_host_set_frame_pacing(int32_t no_wait, int32_t interval);
NP2_HOST_API int32_t np2_host_set_mouse_capture(int32_t enabled);
/* Button changes apply immediately. ITF and memory check settings apply at reset.
	Pass -1 for memory_speed if the host does not expose memckspd. */
NP2_HOST_API int32_t np2_host_set_machine_switches(int32_t swap_buttons, int32_t joy_rapid, int32_t mouse_rapid,
	int32_t itf, int32_t memory_speed);
/* Bits 0 and 1 reserve Alt+Enter and Alt+F4 for the desktop. */
NP2_HOST_API int32_t np2_host_set_shortcuts(int32_t mask);
NP2_HOST_API int32_t np2_host_send_cad(void);
/* Send one Shift-JIS character between frames. Retry on WAIT. */
NP2_HOST_API int32_t np2_host_type_character(int32_t sjis, int32_t kanji_mode);
NP2_HOST_API int32_t np2_host_midi_panic(void);
/* Returns the byte count or -1. Data is available only while paused.
	The borrowed buffer stays valid until resume, clear or close. */
NP2_HOST_API int32_t np2_host_print_job(const uint8_t** data, int32_t* overflow);
NP2_HOST_API int32_t np2_host_clear_print_job(void);
NP2_HOST_API int32_t np2_host_set_menu_active(int32_t open);
enum
{
	NP2_HOST_MENU = 1,
	NP2_HOST_CAPTURE = 2,
	NP2_HOST_FULLSCREEN = 4,
	NP2_HOST_CLOSE = 8,
	NP2_HOST_TOGGLE_NOWAIT = 16
};
/* Consume desktop shortcuts after stepping, including while paused. */
NP2_HOST_API int32_t np2_host_take_shortcuts(void);

/* Pump native events and execute at most one frame. WAIT means the caller
   can yield before trying again. Close the session after EXIT or a device error. */
NP2_HOST_API int32_t np2_host_step(void);
/* Suggested delay after WAIT while running, in milliseconds. */
NP2_HOST_API int32_t np2_host_frame_delay_ms(void);
NP2_HOST_API int32_t np2_host_set_paused(int32_t paused);
NP2_HOST_API int32_t np2_host_reset(void);
NP2_HOST_API void np2_host_close(void);

/* Borrowed UTF-8 text. Copy it before the next call. */
NP2_HOST_API const char *np2_host_error(void);

#ifdef __cplusplus
}
#endif
