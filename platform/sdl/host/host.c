#include <compiler.h>
#include "host_internal.h"
#include "np2.h"
#include "fontmng.h"
#include "inputmng.h"
#include "kbtrans.h"
#include "joymng.h"
#include "scrnmng.h"
#include "soundmng.h"
#include "sysmng.h"
#include "taskmng.h"
#include "sysmenu.h"
#include <core/np2_session.h>
#include <keystat.h>
#include <timing.h>
#include <timemng.h>
#include <calendar.h>
#include <pccore.h>
#include <cpucore.h>
#include <common/parts.h>
#include <audio/s98.h>
#include <audio/sound.h>
#include <statsave.h>
#include <devices/io/iocore.h>
#include <devices/cbus/mpu98ii.h>
#include <devices/cbus/pc9861k.h>
#if defined(SUPPORT_SMPU98)
	#include <devices/cbus/smpu98.h>
#endif
#include <video/font/font.h>
#if defined(SUPPORT_VIDEOFILTER)
	#include <video/vram/videofilter.h>
#endif
#include <dosio.h>
#include <storage/diskimage/fddfile.h>
#include <storage/fdd/newdisk.h>
#include "oemtext.h"
#include <storage/fdd/sxsi.h>
#include <storage/fdd/diskdrv.h>
#if defined(SUPPORT_WAB)
#include <video/wab/wab.h>
#endif
#if defined(SUPPORT_CL_GD5430)
#include <video/wab/cirrus_vga_extern.h>
#endif
#if defined(NP2_HOST_SHARED)
#include <SDL3/SDL_main.h>
#endif

static enum { HOST_CLOSED, HOST_RUNNING, HOST_PAUSED, HOST_STOPPED, HOST_FAILED } state;
static char last_error[4096];
static BOOL device_failed;

const char *np2_host_error(void) { return last_error; }

static int32_t fail(const char *reason) {
	SDL_strlcpy(last_error, reason && *reason ? reason : "Emulator startup failed.",
	            sizeof(last_error));
	return NP2_HOST_ERROR;
}

void np2_sdl_report_error(const char *device, const char *reason) {
	if (device_failed)
		return;
	if (!reason || !*reason)
		reason = "Device unavailable.";
	SDL_snprintf(last_error, sizeof(last_error), "%s: %s", device, reason);
#if defined(NP2_HOST_SHARED)
	device_failed = TRUE;
	taskmng_exit();
#else
	fprintf(stderr, "%s\n", last_error);
	SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, device, reason, scrnmng_window());
#endif
}

static void check_audio(void) {
#if !defined(NOSOUND)
	char error[3072];
	if (np2_audio_take_error(error, sizeof(error))) {
#if !defined(NP2_HOST_SHARED)
		soundrenewal = 1;
#endif
		np2_sdl_report_error("SDL3 audio", error);
	}
#endif
}

static void close_machine(void) {
#if defined(NP2_HOST_SHARED)
	np2_sdl_release_key();
#endif
	sxsi_cancel_cd_change();
	inputmng_deinit();
#if defined(SUPPORT_CL_GD5430)
	pc98_cirrus_vga_shutdown();
#endif
#if defined(SUPPORT_WAB)
	np2wab_shutdown();
#endif
	np2_session_close();
	cmpara_clear();
}

static void close_services(void) {
#if defined(NP2_HOST_SHARED)
	np2_sdl_panels_quit();
#endif
	soundmng_deinitialize();
	sysmng_deinitialize();
}

static void close_display(void) {
	scrnmng_destroy();
#if !defined(NP2_HOST_SHARED)
	sysmenu_destroy();
#endif
	fontmng_deinit();
	TRACETERM();
}

static int32_t prepare_query(NP2HostVisitor visit) {
	if (state != HOST_CLOSED && state != HOST_PAUSED)
		return fail("Pause the emulator before querying settings.");
	if (!visit)
		return fail("A settings visitor is required.");
	last_error[0] = '\0';
#if defined(NP2_HOST_SHARED)
	SDL_SetMainReady();
#endif
	return NP2_HOST_OK;
}

int32_t np2_host_read_settings(const char *config_utf8, NP2HostVisitor visit) {
	if (prepare_query(visit) != NP2_HOST_OK)
		return NP2_HOST_ERROR;
	if (state == HOST_PAUSED && config_utf8)
		return fail("Cannot change configuration files while paused.");
	if (state == HOST_CLOSED && !np2_sdl_load_config(config_utf8, NULL))
		return fail(SDL_GetError());
	np2_sdl_visit_settings(visit);
	return NP2_HOST_OK;
}

int32_t np2_host_list_devices(int32_t kind, NP2HostVisitor visit) {
	if (prepare_query(visit) != NP2_HOST_OK)
		return NP2_HOST_ERROR;
	if (kind == NP2_HOST_JOYSTICK)
		return joymng_enumerate(visit) >= 0 ? NP2_HOST_OK : fail(SDL_GetError());
	if(kind == NP2_HOST_MIDI_INPUT) {
		np2_sdl_list_midi_inputs(visit);
		return NP2_HOST_OK;
	}
	if(kind == NP2_HOST_MIDI_OUTPUT) {
		np2_sdl_list_midi_outputs(visit);
		return NP2_HOST_OK;
	}
	if(kind == NP2_HOST_MIDI_MODULE) {
		for(int i = 0; i < MIDI_OTHER; ++i) {
			visit(cmmidi_mdlname[i], cmmidi_mdlname[i]);
		}
		return NP2_HOST_OK;
	}
#if !defined(NOSOUND)
	if (kind == NP2_HOST_PLAYBACK) {
		/* Balance our own subsystem reference. Never touch the running mixer. */
		if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
			return fail(SDL_GetError());
		int count = 0;
		SDL_AudioDeviceID *ids = SDL_GetAudioPlaybackDevices(&count);
		int32_t result = ids ? NP2_HOST_OK : fail(SDL_GetError());
		for (int i = 0; ids && i < count; ++i) {
			const char *name = SDL_GetAudioDeviceName(ids[i]);
			if (!name) {
				result = fail(SDL_GetError());
				break;
			}
			visit(name, name);
		}
		SDL_free(ids);
		SDL_QuitSubSystem(SDL_INIT_AUDIO);
		return result;
	}
#endif
	return fail("Unsupported device type.");
}

static UINT8 video_mode(int fullscreen, int rotation) {
	UINT8 mode = fullscreen ? SCRNMODE_FULLSCREEN : 0;
	if (rotation == 1)
		mode |= SCRNMODE_ROTATELEFT;
	else if (rotation == 2)
		mode |= SCRNMODE_ROTATERIGHT;
	return mode;
}

static int32_t start_machine(const char *config, int argc, char **argv, void *child) {
	if (state != HOST_CLOSED)
		return fail("An emulator session is already open.");
	last_error[0] = '\0';
	device_failed = FALSE;
#if defined(NP2_HOST_SHARED)
	SDL_SetMainReady();
#endif
	if (!np2_sdl_configure(config, argc, argv))
		return fail(SDL_GetError());

	TRACEINIT();
	if (fontmng_init() != SUCCESS) {
		fail(SDL_GetError());
		TRACETERM();
		return NP2_HOST_ERROR;
	}
	keystat_initialize();
#if !defined(NP2_HOST_SHARED)
	if (sysmenu_create() != SUCCESS) {
		fail("Cannot create the emulator menu.");
		fontmng_deinit();
		TRACETERM();
		return NP2_HOST_ERROR;
	}
#endif
	taskmng_initialize();
	if (scrnmng_create(child) != SUCCESS)
		goto display_error;
	soundmng_initialize();
	commng_initialize();
	sysmng_initialize();
#if defined(NP2_HOST_SHARED)
	np2_sdl_panels_init();
#endif
	if (!np2_session_open()) {
		fail("Cannot initialize the emulator core.");
		goto service_error;
	}
#if defined(SUPPORT_WAB)
	np2wab_init();
#endif
#if defined(SUPPORT_CL_GD5430)
	pc98_cirrus_vga_init();
#endif
	inputmng_init(scrnmng_window());
	if (taskmng_isavail()) {
		scrndraw_redraw();
		np2_session_reset();
#if defined(NP2_HOST_SHARED)
		if(np2cfg.savefddfile) {
			for(REG8 drive = 0; drive < MAX_FDDFILE; ++drive) {
				OEMCHAR image[MAX_PATH];
				file_cpyname(image, np2cfg.fddfile[drive], NELEMENTS(image));
				if(*image) {
					diskdrv_readyfdd(drive, image, 0);
				}
			}
		}
#endif
		scrnmng_setmode(video_mode(np2oscfg.fullscreen, np2oscfg.rotation));
		check_audio();
	}
	if (!taskmng_isavail()) {
		if (!last_error[0])
			fail("Emulator startup was interrupted.");
		close_machine();
		goto service_error;
	}
	np2_sdl_reset_pacing();
	state = HOST_RUNNING;
	return NP2_HOST_OK;

service_error:
	close_services();
display_error:
	taskmng_exit();
	close_display();
	return NP2_HOST_ERROR;
}

int32_t np2_sdl_start(const char *config, int argc, char **argv) {
	return start_machine(config, argc, argv, NULL);
}

int32_t np2_host_open_embedded(const char *config_utf8, void *child_hwnd) {
#if defined(_WIN32)
	if (!child_hwnd)
		return fail("A child HWND is required.");
	return start_machine(config_utf8, 0, NULL, child_hwnd);
#else
	return fail("Embedded output requires Windows.");
#endif
}

int32_t np2_host_open(const char *config_utf8) { return np2_sdl_start(config_utf8, 0, NULL); }

static int32_t stop_result(void) {
	soundmng_stop();
	state = device_failed || scrnmng_failed() ? HOST_FAILED : HOST_STOPPED;
	return state == HOST_FAILED ? NP2_HOST_ERROR : NP2_HOST_EXIT;
}

int32_t np2_host_step(void) {
	int32_t result;
	if (state == HOST_CLOSED)
		return fail("Open the emulator before stepping.");
	if (state == HOST_STOPPED)
		return NP2_HOST_EXIT;
	if (state == HOST_FAILED)
		return NP2_HOST_ERROR;
	if (!taskmng_isavail())
		return stop_result();
	last_error[0] = '\0';
	check_audio();
	if (!taskmng_isavail())
		return stop_result();
	taskmng_rol();
	if (!taskmng_isavail())
		return stop_result();
	if (state == HOST_PAUSED)
		return NP2_HOST_WAIT;
	result = np2_sdl_advance();
	check_audio();
	return taskmng_isavail() ? result : stop_result();
}

static BOOL active(void) { return state == HOST_RUNNING || state == HOST_PAUSED; }

int32_t np2_host_set_font(const char* path_utf8)
{
	if(state != HOST_PAUSED) {
		return fail("Pause the emulator before changing the font.");
	}
	if(!path_utf8 || !*path_utf8 || SDL_strlen(path_utf8) >= sizeof(np2cfg.fontfile)) {
		return fail("The font path is empty or too long.");
	}
	if((file_attr(path_utf8) & FILEATTR_DIRECTORY) || !font_load(path_utf8, FALSE, np2cfg.fontface)) {
		return fail("Cannot load this font. Check the file format and any companion ROM files.");
	}
	SDL_strlcpy(np2cfg.fontfile, path_utf8, sizeof(np2cfg.fontfile));
	gdcs.textdisp |= GDCSCRN_ALLDRAW2;
	last_error[0] = '\0';
	return NP2_HOST_OK;
}

int64_t np2_host_create_disk(const char* temp_utf8, const char* format, int32_t size_mb, int32_t density,
	const char* label_utf8, int32_t blank, int32_t expanding, NP2DiskProgress notify)
{
	if(!temp_utf8 || !*temp_utf8 || SDL_strlen(temp_utf8) >= MAX_PATH) {
		return -1;
	}
	if(!format || !label_utf8 || size_mb < 0) {
		return 0;
	}
	if(*label_utf8) {
		char sjis[17];
		char text[64];
		oemtext_oemtosjis(sjis, sizeof(sjis), label_utf8, (UINT)-1);
		oemtext_sjistooem(text, sizeof(text), sjis, (UINT)-1);
		if(strcmp(text, label_utf8)) {
			return -2;
		}
	}
	FILEH file = file_open_rb(temp_utf8);
	if(file == FILEH_INVALID) {
		return 0;
	}
	FILEPOS length = file_seek(file, 0, FSEEK_END);
	file_close(file);
	if(length != 0) {
		return 0;
	}
	return newdisk_create(temp_utf8, format, size_mb, density, label_utf8, blank, expanding, notify);
}

const char* np2_host_floppy_path(int32_t drive)
{
	if(!active() || drive < 0 || drive >= MAX_FDDFILE || !(fdc.equip & (1 << drive))) {
		return NULL;
	}
	return fdd_diskname((REG8)drive);
}

int32_t np2_host_set_floppy(int32_t drive, const char* path_utf8)
{
	if(state != HOST_PAUSED) {
		return fail("Pause the emulator before changing floppy disks.");
	}
	if(!np2_host_floppy_path(drive)) {
		return fail("This floppy drive is not available.");
	}

	last_error[0] = '\0';
	REG8 drv = (REG8)drive;
	if(!path_utf8) {
		diskdrv_setfdd(drv, NULL, 0);
		return NP2_HOST_OK;
	}

	if(!*path_utf8 || SDL_strlen(path_utf8) >= MAX_PATH) {
		return fail("The image path is empty or too long. Try a shorter path.");
	}
	if(file_attr(path_utf8) & FILEATTR_DIRECTORY) {
		return fail("Select a floppy disk image file.");
	}
	FILEH image = file_open_rb(path_utf8);
	if(image == FILEH_INVALID) {
		return fail("Cannot read the selected floppy disk image.");
	}
	file_close(image);

	UINT previous_type;
	int previous_ro;
	OEMCHAR previous[MAX_PATH];
	SDL_strlcpy(previous, fdd_getfileex(drv, &previous_type, &previous_ro), sizeof(previous));

	/* A delayed insert needs running frames. Complete it now so the paused
		desktop can report a rejected image and restore the previous disk. */
	diskdrv_setfdd(drv, NULL, 0);
	diskdrv_readyfdd(drv, path_utf8, 0);
	if(fdd_diskready(drv)) {
		return NP2_HOST_OK;
	}

	diskdrv_setfdd(drv, NULL, 0);
	if(*previous) {
		diskdrv_readyfddex(drv, previous, previous_type, previous_ro);
		if(!fdd_diskready(drv)) {
			return fail("Cannot load the image or restore the previous disk. The drive is empty.");
		}
	}
	return fail("Cannot mount this image. Check its format and file permissions.");
}

static int32_t disk_kind(int32_t drive)
{
	if(!active() || drive < 0) {
		return NP2_DISK_ABSENT;
	}
#if defined(SUPPORT_SCSI)
	if(drive >= SXSIDRV_SCSI && drive - SXSIDRV_SCSI < (int32_t)NELEMENTS(np2cfg.scsihdd)) {
		return NP2_DISK_SCSI;
	}
#endif
	if(drive >= (int32_t)NELEMENTS(np2cfg.sasihdd)) {
		return NP2_DISK_ABSENT;
	}
#if defined(SUPPORT_IDEIO)
	/* An empty hard disk reports NC at runtime. Use the configured type. */
	switch(np2cfg.idetype[drive]) {
		case SXSIDEV_HDD: return NP2_DISK_IDE;
		case SXSIDEV_CDROM: return NP2_DISK_CDROM;
		default: return NP2_DISK_DISABLED;
	}
#else
	return NP2_DISK_SASI;
#endif
}

static BOOL is_hard_disk(int32_t kind)
{
	return kind == NP2_DISK_IDE || kind == NP2_DISK_SASI || kind == NP2_DISK_SCSI;
}

static BOOL valid_file_path(const char* path)
{
	return path && *path && SDL_strlen(path) < MAX_PATH && !(file_attr(path) & FILEATTR_DIRECTORY);
}

enum
{
	TEXT_COLUMNS = 80,
	TEXT_ROWS = 25,
	TEXT_BYTES = TEXT_ROWS * TEXT_COLUMNS + (TEXT_ROWS - 1) * 2
};

/* A double-byte Shift-JIS character occupies two cells. Preserve spaces and CRLF. */
static UINT read_text_screen(UINT8* text)
{
	UINT length = 0;
	for(int row = 0; row < TEXT_ROWS; ++row) {
		if(row) {
			text[length++] = '\r';
			text[length++] = '\n';
		}
		for(int col = 0; col < TEXT_COLUMNS; ++col) {
			UINT offset = 0xa0000 + 2 * (row * TEXT_COLUMNS + col);
			UINT8 ch = mem[offset];
			UINT8 second = mem[offset + 1];
			if(second && col + 1 < TEXT_COLUMNS && ch >= 1 && ch <= 0x5e && second >= 0x21 && second <= 0x7e) {
				UINT sjis = jis2sjis(((ch + 0x20) << 8) | second);
				text[length++] = (UINT8)(sjis >> 8);
				text[length++] = (UINT8)sjis;
				++col;
			} else {
				bool printable = (ch >= 0x20 && ch <= 0x7e) || (ch >= 0xa1 && ch <= 0xdf);
				text[length++] = !second && printable ? ch : ' ';
			}
		}
	}

	return length;
}

int32_t np2_host_copy_screen(int32_t source, uint8_t* data, int32_t capacity, int32_t* width, int32_t* height)
{
	if(state != HOST_PAUSED) {
		return fail("Pause the emulator before copying the screen.");
	}
	if(!width || !height || capacity < 0) {
		return fail("Invalid screen buffer parameters.");
	}
	last_error[0] = '\0';
	*width = *height = 0;
	if(source == NP2_SCREEN_TEXT) {
		if(data && capacity < TEXT_BYTES) {
			return fail("The text buffer is too small.");
		}
		return data ? (int32_t)read_text_screen(data) : TEXT_BYTES;
	}
	int bytes = scrnmng_copy_bgra(source, data, capacity, width, height);
	return bytes < 0 ? fail(SDL_GetError()) : bytes;
}

static int32_t export_text(const char* path)
{
	UINT8 text[TEXT_BYTES];
	UINT length = read_text_screen(text);
	FILEH file = file_create(path);
	if(file == FILEH_INVALID) {
		return fail("Cannot create the text file.");
	}
	UINT count = file_write(file, text, length);
	if(file_close(file) != 0 || count != length) {
		return fail("Could not write the entire text screen.");
	}
	return NP2_HOST_OK;
}

int32_t np2_host_export(int32_t kind, const char* temp_utf8)
{
	if(state != HOST_PAUSED) {
		return fail("Pause the emulator before exporting.");
	}
	if(!valid_file_path(temp_utf8)) {
		return fail("The export path is invalid or too long.");
	}
	last_error[0] = '\0';
	if(kind == NP2_EXPORT_BMP) {
		return scrnmng_save_bmp(temp_utf8) ? NP2_HOST_OK : fail(SDL_GetError());
	}
	if(kind == NP2_EXPORT_TXT) {
		return export_text(temp_utf8);
	}
	if(S98_isopened()) {
		return fail("Stop the S98 log before starting another recording.");
	}
#if defined(SUPPORT_WAVEREC) && !defined(DISABLE_SOUND)
	if(sound_isrecording()) {
		return fail("Stop the WAV recording before starting another recording.");
	}
	if(kind == NP2_EXPORT_WAV) {
		if(sound_recstart(temp_utf8) != SUCCESS) {
			return fail("Could not start WAV recording. Check that audio is enabled and the folder is writable.");
		}
		return NP2_HOST_OK;
	}
#endif
	if(kind == NP2_EXPORT_S98) {
		return S98_open(temp_utf8) == SUCCESS ? NP2_HOST_OK : fail("Could not start the S98 log.");
	}
	return fail("This export format is not available.");
}

int32_t np2_host_stop_recording(void)
{
	if(state == HOST_CLOSED) {
		return fail("No emulator session is open.");
	}
#if defined(SUPPORT_S98)
	if(S98_isopened()) {
		return S98_close() == SUCCESS ? NP2_HOST_OK : fail("Could not finish writing the S98 log.");
	}
#endif
#if defined(SUPPORT_WAVEREC) && !defined(DISABLE_SOUND)
	if(sound_isrecording()) {
		return sound_recstop() == SUCCESS ? NP2_HOST_OK : fail("Could not finish writing the WAV recording.");
	}
#endif
	return fail("No recording is active.");
}

int32_t np2_host_save_state(const char* temp_utf8)
{
	if(state != HOST_PAUSED && state != HOST_STOPPED) {
		return fail("Pause the emulator before saving a state.");
	}
	if(!valid_file_path(temp_utf8)) {
		return fail("The save path is invalid or too long.");
	}
	if(sxsi_pending_cd(NULL) >= 0) {
		return fail("Wait for the CD change to finish before saving.");
	}
	last_error[0] = '\0';
	if(statsave_save(temp_utf8) != STATFLAG_SUCCESS) {
		return fail("Could not save the state. Check the available disk space and file permissions.");
	}
	/* Reopen the file and verify the final section before replacing the old slot. */
	if(statsave_check(temp_utf8, NULL, 0) & ~STATFLAG_DISKCHG) {
		return fail("The saved state failed verification. The previous state is unchanged.");
	}
	return NP2_HOST_OK;
}

int32_t np2_host_load_state(const char* path_utf8, int32_t allow_disk_changes)
{
	if(state != HOST_PAUSED) {
		return fail("Pause the emulator before loading a state.");
	}
	if(!valid_file_path(path_utf8)) {
		return fail("The state path is invalid or too long.");
	}
	if(sxsi_pending_cd(NULL) >= 0) {
		return fail("Wait for the CD change to finish before loading a state.");
	}
	last_error[0] = '\0';
	int check = statsave_check(path_utf8, last_error, sizeof(last_error));
	if(check & ~STATFLAG_DISKCHG) {
		return fail("The state is missing, damaged or incompatible with this emulator.");
	}
	if((check & STATFLAG_DISKCHG) && !allow_disk_changes) {
		return NP2_HOST_DISK_CHANGED;
	}
	last_error[0] = '\0';
	scrnmng_forget_frames();
#if defined(NP2_HOST_SHARED)
	np2_sdl_release_key();
#endif
	int result = statsave_load(path_utf8);
	if(result == STATFLAG_FAILURE) {
		/* The loader can fail after replacing memory and detaching drives. */
		np2_session_reset();
	} else {
		for(int i = 0; i < NELEMENTS(sxsi_dev); ++i) {
			REG8 drive = sxsi_dev[i].drv;
			if(is_hard_disk(disk_kind(drive))) {
				diskdrv_setsxsi(drive, sxsi_getfilename(drive));
			}
		}
	}
	/* Both load and reset can restart audio while the desktop is still paused. */
	soundmng_stop();
	scrndraw_redraw();
	np2_sdl_reset_pacing();
	check_audio();
	if(!taskmng_isavail()) {
		return stop_result();
	}
	if(result == STATFLAG_FAILURE) {
		return fail("Could not restore the state. The emulator has been reset.");
	}
	return NP2_HOST_OK;
}

int32_t np2_host_hard_disk(int32_t drive, const char** configured, const char** mounted)
{
	int32_t kind = disk_kind(drive);
	if(!configured || !mounted) {
		return NP2_DISK_ABSENT;
	}
	*configured = "";
	*mounted = "";
#if defined(SUPPORT_IDEIO)
	if(kind == NP2_DISK_CDROM) {
		const char* pending;
		if(sxsi_pending_cd(&pending) == drive) {
			*configured = pending;
			*mounted = NULL;
		} else {
			const char* current = sxsi_getfilename((REG8)drive);
			*configured = np2cfg.idecd[drive];
			*mounted = current ? current : "";
		}
	}
#endif
	if(is_hard_disk(kind)) {
		const char* current = sxsi_getfilename((REG8)drive);
		*configured = diskdrv_getsxsi((REG8)drive);
		if(current) {
			*mounted = current;
		}
	}
	return kind;
}

int32_t np2_host_set_cdrom(int32_t drive, const char* path_utf8)
{
	if(state != HOST_PAUSED || disk_kind(drive) != NP2_DISK_CDROM ||
		sxsi_getdevtype((REG8)drive) != SXSIDEV_CDROM) {
		return fail("Pause the emulator and select an active CD-ROM drive.");
	}

	last_error[0] = '\0';
	REG8 drv = (REG8)drive;
	int changing = sxsi_pending_cd(NULL);
	if(changing >= 0) {
		if(changing != drive || path_utf8) {
			return fail("A disc change is in progress. Resume emulation or eject the pending disc.");
		}
		sxsi_cancel_cd_change();
	}

	if(path_utf8) {
		if(!*path_utf8 || SDL_strlen(path_utf8) >= MAX_PATH) {
			return fail("The image path is empty or too long. Try a shorter path.");
		}
		if(file_attr(path_utf8) & FILEATTR_DIRECTORY) {
			return fail("Select a CD image file.");
		}
		FILEH image = file_open_rb(path_utf8);
		if(image == FILEH_INVALID) {
			return fail("Cannot read the selected CD image.");
		}
		file_close(image);
		/* Validate before ejecting. The core reopens the image after the guest sees an empty tray. */
		if(sxsi_getfilename(drv)) {
			_SXSIDEV probe = { 0 };
			probe.drv = drv;
			probe.devtype = SXSIDEV_CDROM;
			if(sxsicd_open(&probe, path_utf8) != SUCCESS) {
				return fail("Cannot open the new CD image. The current disc is still inserted.");
			}
			probe.close(&probe);
			probe.destroy(&probe);
		}
	}

	/* sxsi_devopen also returns FAILURE when it has queued a replacement. */
	if(sxsi_devopen(drv, path_utf8) == SUCCESS || sxsi_pending_cd(NULL) == drive) {
		return NP2_HOST_OK;
	}
	return fail("Cannot open the CD image. Check its format and any referenced track files.");
}

static BOOL disk_selected_elsewhere(REG8 drive, const char* path)
{
	for(int i = 0; i < NELEMENTS(sxsi_dev); i++) {
		REG8 other = sxsi_dev[i].drv;
		int32_t kind = disk_kind(other);
		if(other == drive || !is_hard_disk(kind)) {
			continue;
		}
		const char* selected = diskdrv_getsxsi(other);
#ifdef _WIN32
		int comparison = SDL_strcasecmp(path, selected);
#else
		int comparison = SDL_strcmp(path, selected);
#endif
		if(comparison == 0) {
			return TRUE;
		}
	}
	return FALSE;
}

int32_t np2_host_set_hard_disk(int32_t drive, const char* path_utf8)
{
	if(state != HOST_PAUSED) {
		return fail("Pause the emulator before changing hard disks.");
	}
	int32_t kind = disk_kind(drive);
	if(!is_hard_disk(kind)) {
		return fail("This slot is not configured for a hard disk.");
	}

	last_error[0] = '\0';
	REG8 drv = (REG8)drive;
	if(path_utf8) {
		if(!*path_utf8 || SDL_strlen(path_utf8) >= MAX_PATH) {
			return fail("The image path is empty or too long. Try a shorter path.");
		}
		if(file_attr(path_utf8) & (FILEATTR_DIRECTORY | FILEATTR_READONLY)) {
			return fail("Select a writable hard disk image.");
		}
		if(disk_selected_elsewhere(drv, path_utf8)) {
			return fail("This image is already selected for another hard disk.");
		}

		/* Check the image with the core's loader without disconnecting the guest's disk. */
		_SXSIDEV probe = { 0 };
		probe.drv = drv;
		probe.devtype = SXSIDEV_HDD;
		if(sxsihdd_open(&probe, path_utf8) != SUCCESS) {
			return fail("Cannot open this hard disk image. Check its format and write permissions.");
		}
		probe.close(&probe);
	}

	diskdrv_setsxsi(drv, path_utf8);
	return NP2_HOST_OK;
}

int32_t np2_host_get_speed(int32_t* multiplier, uint32_t* percent)
{
	if(!active() || !multiplier || !percent) {
		return fail("Cannot read the current CPU and emulation speeds.");
	}
	*multiplier = (int32_t)pccore.maxmultiple;
	*percent = np2cfg.emuspeed;
	return NP2_HOST_OK;
}

int32_t np2_host_set_cpu_multiplier(int32_t multiplier)
{
	if(!active() || multiplier < 0 || multiplier > CPU_MULTIPLE_MAX ||
		(uint64_t)pccore.baseclock * (uint32_t)multiplier > UINT32_MAX) {
		return fail("Invalid CPU multiplier or inactive session.");
	}
	pccore_set_multiplier((UINT)multiplier);
	np2_sdl_reset_pacing();
	return NP2_HOST_OK;
}

int32_t np2_host_set_emulation_speed(int32_t percent)
{
	if(!active() || percent < 1 || percent > UINT16_MAX) {
		return fail("Invalid emulation speed or inactive session.");
	}
	np2cfg.emuspeed = (UINT32)percent;
	timing_setspeed(np2cfg.emuspeed * 128 / 100);
	/* A timed preset takes precedence over unrestricted execution. */
	np2oscfg.NOWAIT = 0;
	np2_sdl_reset_pacing();
	return NP2_HOST_OK;
}

int32_t np2_host_set_cpu_timing(int32_t catch_up, int32_t dynamic_cpu, int32_t priority)
{
	if(!active() || catch_up < 0 || catch_up > 65535 || priority < 0 || priority > 100) {
		return fail("Invalid CPU timing settings or inactive session.");
	}
#if defined(SUPPORT_ASYNC_CPU)
	np2cfg.asynccpu = dynamic_cpu != 0;
	np2cfg.asynclvl = (UINT8)priority;
#else
	if(dynamic_cpu) {
		return fail("Dynamic CPU clock adjustment is unavailable.");
	}
#endif
	np2oscfg.cpustabf = (UINT16)catch_up;
	np2_sdl_reset_pacing();
	return NP2_HOST_OK;
}

int32_t np2_host_get_clock_status(uint64_t* cycles, uint32_t* draws, int32_t* dynamic_cpu)
{
	if(!active() || !cycles || !draws || !dynamic_cpu) {
		return fail("Cannot read the CPU and frame counters.");
	}
	*cycles = executed_cycles;
	*draws = drawcount;
#if defined(SUPPORT_ASYNC_CPU)
	*dynamic_cpu = np2cfg.asynccpu != 0;
#else
	*dynamic_cpu = 0;
#endif
	return NP2_HOST_OK;
}

int32_t np2_host_get_audio_status(int32_t* queued_ms, uint32_t* underruns, uint32_t* dropped_blocks)
{
	if(!active() || !queued_ms || !underruns || !dropped_blocks) {
		return fail("Cannot read the audio counters.");
	}
#if defined(NOSOUND)
	*queued_ms = -1;
	*underruns = 0;
	*dropped_blocks = 0;
#else
	*queued_ms = np2_audio_status(underruns, dropped_blocks);
#endif
	return NP2_HOST_OK;
}

int32_t np2_host_get_calendar(int32_t* real, int32_t* date, int32_t* time, int64_t* offset)
{
	if(state != HOST_PAUSED || !real || !date || !time || !offset) {
		return fail("Pause the emulator before reading the calendar.");
	}
	*real = np2cfg.calendar != 0;
	*date = cal.dt.year * 10000 + cal.dt.month * 100 + cal.dt.day;
	*time = cal.dt.hour * 10000 + cal.dt.minute * 100 + cal.dt.second;
	*offset = np2cfg.cal_vofs;
	return NP2_HOST_OK;
}

int32_t np2_host_set_calendar(int32_t real, int32_t date, int32_t time)
{
	if(state != HOST_PAUSED) {
		return fail("Pause the emulator before setting the calendar.");
	}
	if(!real) {
		int year = date / 10000;
		int month = date / 100 % 100;
		int day = date % 100;
		if(year < 1980 || year > 2079 || month < 1 || month > 12 || day < 1 ||
			day > SDL_GetDaysInMonth(year, month) || time < 0 || time > 235959 || time / 100 % 100 > 59 || time % 100 > 59) {
			return fail("Choose a valid date from 1980 through 2079 and a 24-hour time.");
		}
		int weekday = SDL_GetDayOfWeek(year, month, day);
		if(weekday < 0) {
			return fail(SDL_GetError());
		}
		/* Month and weekday share one byte. The other fields use packed BCD. */
		UINT8 bcd[6];
		bcd[0] = AdjustAfterMultiply((UINT8)(year % 100));
		bcd[1] = (UINT8)((month << 4) | weekday);
		bcd[2] = AdjustAfterMultiply((UINT8)day);
		bcd[3] = AdjustAfterMultiply((UINT8)(time / 10000));
		bcd[4] = AdjustAfterMultiply((UINT8)(time / 100 % 100));
		bcd[5] = AdjustAfterMultiply((UINT8)(time % 100));
		np2cfg.calendar = 0;
		calendar_set(bcd);
		cal.steps = 0;
	} else {
		np2cfg.calendar = 1;
		cal.realchg = 1;
	}
	return NP2_HOST_OK;
}

int32_t np2_host_set_video_mode(int32_t fullscreen, int32_t rotation) {
	if (!active() || rotation < 0 || rotation > 2)
		return fail("Invalid video mode or inactive session.");
	scrnmng_setmode(video_mode(fullscreen, rotation));
	return taskmng_isavail() ? NP2_HOST_OK : stop_result();
}

int32_t np2_host_get_window(int32_t* width, int32_t* height, int32_t* focused)
{
	if(!active() || !width || !height || !focused) {
		return fail("Cannot read the video window.");
	}
	scrnmng_getsize(width, height);
	*focused = (SDL_GetWindowFlags(scrnmng_window()) & SDL_WINDOW_INPUT_FOCUS) != 0;
	return NP2_HOST_OK;
}

int32_t np2_host_set_window_scale(int32_t eighths)
{
	if(!active() || eighths < 1 || eighths > 255) {
		return fail("Invalid window scale or inactive session.");
	}
	return scrnmng_set_window_scale(eighths) ? NP2_HOST_OK : fail(SDL_GetError());
}

int32_t np2_host_mute_background(int32_t muted)
{
	if(!active()) {
		return fail("Open the emulator before muting playback.");
	}
#if !defined(NOSOUND)
	np2_audio_mute(1u, muted != 0);
#else
	(void)muted;
#endif
	return NP2_HOST_OK;
}

#if defined(NP2_HOST_SHARED)
int32_t np2_host_draw_panel(int32_t kind, uint8_t* pixels, int32_t capacity, int32_t* width, int32_t* height)
{
	if(!active() || !width || !height || capacity < 0 || kind < NP2_PANEL_OFF || kind > NP2_PANEL_MEMORY) {
		return fail("Invalid auxiliary window request.");
	}
	int32_t result = np2_sdl_draw_panel(kind, pixels, capacity, width, height, state == HOST_PAUSED);
	return result == NP2_HOST_ERROR ? fail("Cannot render the auxiliary window.") : result;
}

int32_t np2_host_soft_key(int32_t x, int32_t y)
{
	if(!active() || (x >= 0 && state == HOST_PAUSED)) {
		return NP2_HOST_WAIT;
	}
	return np2_sdl_soft_key(x, y);
}

uint32_t np2_host_take_activity(void)
{
	return active() ? np2_sdl_take_activity() : 0;
}
#endif

int32_t np2_host_set_video_filter(int32_t enabled, int32_t profile, const uint32_t* values, int32_t count)
{
#if defined(SUPPORT_VIDEOFILTER)
	if(state != HOST_PAUSED || !hVFMng1 || !values || profile < 0 || profile >= np2cfg.vf1_pcount ||
		count != (int32_t)(sizeof(np2cfg.vf1_param) / sizeof(*values))) {
		return fail("Invalid video filter settings or inactive session.");
	}
	memcpy(np2cfg.vf1_param, values, sizeof(np2cfg.vf1_param));
	for(uint8_t i = 0; i < np2cfg.vf1_pcount; ++i) {
		for(uint8_t j = 0; j < np2cfg.vf1_profile[i][0]; ++j) {
			VideoFilter_LoadFilter(hVFMng1, i, j, np2cfg.vf1_param[i][j]);
		}
	}
	np2cfg.vf1_enable = enabled != 0;
	np2cfg.vf1_pno = (uint8_t)profile;
	VideoFilter_SetEnable(hVFMng1, np2cfg.vf1_enable);
	VideoFilter_SetProfileNo(hVFMng1, np2cfg.vf1_pno);
	scrndraw_redraw();
	return NP2_HOST_OK;
#else
	(void)enabled;
	(void)profile;
	(void)values;
	(void)count;
	return fail("Video filters are unavailable in this build.");
#endif
}

int32_t np2_host_set_display_timing(int32_t display_sync, int32_t real_palettes)
{
	if(!active()) {
		return fail("Open the emulator before changing display timing.");
	}
	np2cfg.DISPSYNC = display_sync != 0;
	np2cfg.RASTER = real_palettes != 0;
	return NP2_HOST_OK;
}

int32_t np2_host_set_frame_pacing(int32_t no_wait, int32_t interval) {
	if (!active() || interval < 0 || interval > 255)
		return fail("Invalid frame interval or inactive session.");
	np2oscfg.NOWAIT = no_wait != 0;
	np2oscfg.DRAW_SKIP = (UINT8)interval;
	np2_sdl_reset_pacing();
	return NP2_HOST_OK;
}

int32_t np2_host_print_job(const uint8_t** data, int32_t* overflow)
{
	if(!active()) {
		return fail("No emulator session is open.");
	}
	if(data && state != HOST_PAUSED) {
		*data = NULL;
		data = NULL;
	}
	return cmpara_job(data, overflow);
}

int32_t np2_host_clear_print_job(void)
{
	if(state != HOST_PAUSED) {
		return fail("Pause the emulator before clearing printer data.");
	}
	cmpara_clear();
	return NP2_HOST_OK;
}

int32_t np2_host_midi_panic(void)
{
	if(!active()) {
		return fail("No emulator session is open.");
	}
	rs232c_midipanic();
	mpu98ii_midipanic();
#if defined(SUPPORT_SMPU98)
	smpu98_midipanic();
#endif
	pc9861k_midipanic();
	return device_failed ? NP2_HOST_ERROR : NP2_HOST_OK;
}

int32_t np2_host_set_machine_switches(int32_t swap_buttons, int32_t joy_rapid, int32_t mouse_rapid,
	int32_t itf, int32_t memory_speed)
{
	if(!active() || memory_speed < -1 || memory_speed > 255) {
		return fail("Invalid memory check speed or inactive session.");
	}
#if defined(SUPPORT_FAST_MEMORYCHECK)
	if(memory_speed >= 0) {
		np2cfg.memcheckspeed = (UINT8)memory_speed;
	}
#else
	if(memory_speed != -1) {
		return fail("Fast memory check is not available in this build.");
	}
#endif
	np2cfg.BTN_MODE = swap_buttons != 0;
	np2cfg.BTN_RAPID = joy_rapid != 0;
	np2cfg.MOUSERAPID = mouse_rapid != 0;
	np2cfg.ITF_WORK = itf != 0;
	return NP2_HOST_OK;
}

int32_t np2_host_set_mouse_capture(int32_t enabled) {
	if (!active())
		return fail("Cannot capture input without an active session.");
	inputmng_set_capture(enabled != 0);
	return taskmng_isavail() ? NP2_HOST_OK : stop_result();
}

int32_t np2_host_set_menu_active(int32_t open) {
	if (!active())
		return fail("Cannot change menu state without an active session.");
	inputmng_set_menu(open != 0);
	return taskmng_isavail() ? NP2_HOST_OK : stop_result();
}

int32_t np2_host_take_shortcuts(void) { return active() ? inputmng_take_shortcuts() : 0; }

int32_t np2_host_set_shortcuts(int32_t mask)
{
	if(!active() || mask < 0 || mask > 255) {
		return fail("Invalid shortcut settings or inactive session.");
	}
	np2oscfg.shortcut = (UINT8)mask;
	return NP2_HOST_OK;
}

int32_t np2_host_send_cad(void)
{
	if(!active() || keybrd.buffers > KB_BUF - 6) {
		return fail("The keyboard is busy. Try again after resuming the emulator.");
	}
	/* GRPH is the PC-98 equivalent of Alt. */
	static const UINT8 keys[] = { 0x73, 0x74, 0x39, 0xb9, 0xf4, 0xf3 };
	for(int i = 0; i < NELEMENTS(keys); ++i) {
		keyboard_send(keys[i]);
	}
	return NP2_HOST_OK;
}

int32_t np2_host_type_character(int32_t sjis, int32_t kanji_mode)
{
	if(!active() || sjis <= 0 || sjis > 0xffff) {
		return fail("Invalid character or inactive session.");
	}
	if(state == HOST_PAUSED || keybrd.buffers >= KB_BUF / 2 || keystat.ref[0x70] != NKEYREF_NC ||
		keystat.ref[0x73] != NKEYREF_NC || keystat.ref[0x74] != NKEYREF_NC) {
		return NP2_HOST_WAIT;
	}
	if(!sdlkbd_type_character((UINT)sjis, kanji_mode)) {
		return fail("The PC-98 keyboard cannot type this character.");
	}
	return NP2_HOST_OK;
}

int32_t np2_host_set_paused(int32_t paused) {
	if (state != HOST_RUNNING && state != HOST_PAUSED)
		return fail("Cannot pause an inactive session.");
	if ((state == HOST_PAUSED) == (paused != 0))
		return NP2_HOST_OK;
	inputmng_set_paused(paused != 0);
	if (paused) {
#if defined(NP2_HOST_SHARED)
		np2_sdl_release_key();
#endif
		soundmng_stop();
		state = HOST_PAUSED;
	} else {
		np2_sdl_reset_pacing();
		soundmng_play();
		state = HOST_RUNNING;
	}
	check_audio();
	return taskmng_isavail() ? NP2_HOST_OK : stop_result();
}

int32_t np2_host_reset(void) {
	if (state != HOST_RUNNING && state != HOST_PAUSED)
		return fail("Cannot reset an inactive session.");
	last_error[0] = '\0';
	scrnmng_forget_frames();
#if defined(NP2_HOST_SHARED)
	np2_sdl_release_key();
#endif
	np2_session_reset();
	np2_sdl_reset_pacing();
	if (state == HOST_PAUSED)
		soundmng_stop();
	check_audio();
	return taskmng_isavail() ? NP2_HOST_OK : stop_result();
}

void np2_host_close(void) {
	if (state == HOST_CLOSED)
		return;
	taskmng_exit();
	close_machine();
	close_services();
	close_display();
	state = HOST_CLOSED;
}
