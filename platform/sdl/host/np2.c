#include <compiler.h>
#include	<common/strres.h>
#include	"np2.h"
#if defined(CPUCORE_IA32)
#include	<cpu.h>
#endif
#include	"dosio.h"
#include "host_internal.h"
#include <core/np2_session.h>
#include "kbdmng.h"
#include	"fontmng.h"
#include	"joymng.h"
#include	"scrnmng.h"
#include	"soundmng.h"
#include	"taskmng.h"
#include	"ini.h"
#include	<pccore.h>
#include	<statsave.h>
#include	<devices/io/iocore.h>
#include	<storage/fdd/sxsi.h>
#include	<storage/fdd/diskdrv.h>
#include <menu/vramhdl.h>
#include <menu/base/menubase.h>
#if defined(SUPPORT_WAB)
#include	<video/wab/wab.h>
#endif

static const char appname[] =
#if defined(CPUCORE_IA32)
    "sdlnp21kai"
#else
    "sdlnp2kai"
#endif
;

NP2OSCFG np2oscfg = {
	0,			/* NOWAIT */
	0,			/* DRAW_SKIP */

	KEY_KEY106,		/* KEYBOARD */

	0,			/* JOYPAD1 */
	0,			/* JOYPAD2 */
	{ 1, 2, 5, 6 },		/* JOY1BTN */
	{
		{ 0, 1 },		/* JOYAXISMAP[0] */
		{ 0, 1 },		/* JOYAXISMAP[1] */
	},
	{
		{ 0, 1, 0xff, 0xff },	/* JOYBTNMAP[0] */
		{ 0, 1, 0xff, 0xff },	/* JOYBTNMAP[1] */
	},
	{ "", "" },		/* JOYDEV */

	0,			/* resume */
	0,			/* jastsnd */
	0,			/* I286SAVE */
	1,			/* xrollkey */

	SNDDRV_SDL,		/* snddrv */
	{ "", "" }, 		/* MIDIDEV */
#if defined(SUPPORT_SMPU98)
	{ "", "" }, 		/* MIDIDEVA */
	{ "", "" }, 		/* MIDIDEVB */
#endif
	0,			/* MIDIWAIT */

	{ TRUE, COMPORT_MIDI, 0, 0x3e, 19200, "", "", "", "" },	/* mpu */
#if defined(SUPPORT_SMPU98)
	{ TRUE, COMPORT_MIDI, 0, 0x3e, 19200, "", "", "", "" },	/* s-mpu */
	{ TRUE, COMPORT_MIDI, 0, 0x3e, 19200, "", "", "", "" },	/* s-mpu */
#endif
	{
		{ TRUE, COMPORT_NONE, 0, 0x3e, 19200, "", "", "", "" },/* com1 */
		{ TRUE, COMPORT_NONE, 0, 0x3e, 19200, "", "", "", "" },/* com2 */
		{ TRUE, COMPORT_NONE, 0, 0x3e, 19200, "", "", "", "" },/* com3 */
	},

	0,			/* readonly */
};

BOOL s98logging = FALSE;
int s98log_count = 0;

char hddfolder[MAX_PATH];
char fddfolder[MAX_PATH];
char bmpfilefolder[MAX_PATH];
UINT bmpfilenumber;
char modulefile[MAX_PATH];
char draw32bit;

unsigned int np2_main_disk_images_count = 0;
static unsigned int np2_main_cd_images_count = 0;
OEMCHAR np2_main_disk_images_paths[50][MAX_PATH] = {0};
static OEMCHAR np2_main_cd_images_paths[5][MAX_PATH] = {0};
static unsigned int np2_main_cd_drv[5] = {0xF, 0xF, 0xF, 0xF, 0xF};

UINT8 scrnmode = 0;

#if !defined(NP2_HOST_SHARED)
static void usage(const char *progname) {

	printf("Usage: %s [options]\n", progname);
	printf("\t--help   [-h]        : print this message\n");
	printf("\t--config [-c] <file> : specify config file\n");
	printf("\t--list-joysticks       list joystick indices for Joy1_dev\n");
#if !defined(NOSOUND)
	printf("\t--list-audio-devices   list playback device names for snddev_n\n");
#endif
}

#if !defined(NOSOUND)
static void print_audio_device(const char *name, void *context) {
	(void)context;
	puts(name);
}

static int list_audio_devices(void) {
	char error[3072];
	np2_audio_init();
	np2_audio_devices(print_audio_device, NULL);
	int failed = np2_audio_take_error(error, sizeof(error));
	np2_audio_quit();
	if (failed)
		fprintf(stderr, "%s\n", error);
	return failed ? FAILURE : SUCCESS;
}
#endif

#endif
// ---- resume

static void getstatfilename(OEMCHAR *path, const OEMCHAR *ext, int size)
{
	OEMCHAR filename[32];
	OEMSNPRINTF(filename, sizeof(filename), OEMTEXT("np2.%s"), ext);

	file_cpyname(path, file_getcd(filename), size);
}

int flagsave(const OEMCHAR *ext) {

	OEMCHAR	path[MAX_PATH];

	getstatfilename(path, ext, sizeof(path));
	return statsave_save(path);
}

void flagdelete(const OEMCHAR *ext) {

	OEMCHAR	path[MAX_PATH];

	getstatfilename(path, ext, sizeof(path));
	file_delete(path);
}

int flagload(const OEMCHAR *ext, const OEMCHAR *title, BOOL force) {

	int		ret;
	int		id;
	OEMCHAR	path[MAX_PATH];
	OEMCHAR	buf[1024];
	OEMCHAR	buf2[1024 + 256];

	getstatfilename(path, ext, sizeof(path));
	id = DID_YES;
	ret = statsave_check(path, buf, sizeof(buf));
	if (ret & (~STATFLAG_DISKCHG)) {
		menumbox("Couldn't restart", title, MBOX_OK | MBOX_ICONSTOP);
		id = DID_NO;
	}
	else if ((!force) && (ret & STATFLAG_DISKCHG)) {
		OEMSNPRINTF(buf2, sizeof(buf2), OEMTEXT("Conflict!\n\n%s\nContinue?"), buf);
		id = menumbox(buf2, title, MBOX_YESNOCAN | MBOX_ICONQUESTION);
	}
	if (id == DID_YES && statsave_load(path) == STATFLAG_FAILURE) {
		menumbox("Couldn't load the saved state.", title, MBOX_OK | MBOX_ICONSTOP);
		return DID_NO;
	}
	return(id);
}

void changescreen(UINT8 newmode) { scrnmng_setmode(newmode); }

int is_absolute(const char *path)
{
  if (path[0] == '/' || path[1] == ':')
    return 1;
  if (path[0] == '\\' && path[1] == '\\')
    return 1;
#if defined (_3DS) || defined (PSP) || defined (VITA)
  char *pcolon = strchr(path, ':');
  if (pcolon != NULL && pcolon[1] == '/')
    return 1;
#endif
  return 0;
}

void np2_main_getfullpath(char* fullpath, const char* file, const char* base_dir) {
  int len;

  milstr_ncpy(fullpath, file, MAX_PATH);
  len = OEMSTRLEN(fullpath);
  if(len > 1) {
    if(!is_absolute(fullpath)) {
      milstr_ncpy(fullpath, base_dir, MAX_PATH);
      file_setseparator(fullpath, MAX_PATH);
      milstr_ncat(fullpath, file, MAX_PATH);
    }
  }
}

char np2_isfdimage(const char *file, const int len) {
  char fd = 0;
  const char *ext;

  if(len > 4) {
    ext = file + len - 4;
    if      (milstr_cmp(ext, ".d88") == 0) fd = 1;
    else if (milstr_cmp(ext, ".d98") == 0) fd = 1;
    else if (milstr_cmp(ext, ".fdi") == 0) fd = 1;
    else if (milstr_cmp(ext, ".hdm") == 0) fd = 1;
    else if (milstr_cmp(ext, ".xdf") == 0) fd = 1;
    else if (milstr_cmp(ext, ".dup") == 0) fd = 1;
    else if (milstr_cmp(ext, ".2hd") == 0) fd = 1;
    else if (milstr_cmp(ext, ".nfd") == 0) fd = 1;
    else if (milstr_cmp(ext, ".fdd") == 0) fd = 1;
    else if (milstr_cmp(ext, ".hd4") == 0) fd = 1;
    else if (milstr_cmp(ext, ".hd5") == 0) fd = 1;
    else if (milstr_cmp(ext, ".hd9") == 0) fd = 1;
    else if (milstr_cmp(ext, ".h01") == 0) fd = 1;
    else if (milstr_cmp(ext, ".hdb") == 0) fd = 1;
    else if (milstr_cmp(ext, ".ddb") == 0) fd = 1;
    else if (milstr_cmp(ext, ".dd6") == 0) fd = 1;
    else if (milstr_cmp(ext, ".dd9") == 0) fd = 1;
    else if (milstr_cmp(ext, ".dcp") == 0) fd = 1;
    else if (milstr_cmp(ext, ".dcu") == 0) fd = 1;
    else if (milstr_cmp(ext, ".flp") == 0) fd = 1;
    else if (milstr_cmp(ext, ".bin") == 0) fd = 1;
    else if (milstr_cmp(ext, ".tfd") == 0) fd = 1;
    else if (milstr_cmp(ext, ".fim") == 0) fd = 1;
    else if (milstr_cmp(ext, ".img") == 0) fd = 1;
    else if (milstr_cmp(ext, ".ima") == 0) fd = 1;
  }

  return fd;
}

static void read_playlist(const char *file) {
	char line[MAX_PATH];
	char name[MAX_PATH];
	char base_dir[MAX_PATH];
	FILEH stream = file_open_rb(file);
	if (!stream)
		return;
	file_cpyname(base_dir, file, NELEMENTS(base_dir));
	file_cutname(base_dir);

	while (np2_main_disk_images_count < NELEMENTS(np2_main_disk_images_paths) &&
	       fgets(line, sizeof(line), stream)) {
		if (line[0] == '#')
			continue;
		line[strcspn(line, "\r\n")] = '\0';
		char *entry = line;
		if (*entry == '"')
			++entry;
		size_t length = strlen(entry);
		if (length && entry[length - 1] == '"')
			entry[--length] = '\0';
		if (length <= 4)
			continue;
		np2_main_getfullpath(name, entry, base_dir);
		if (np2_isfdimage(name, OEMSTRLEN(name))) {
			file_cpyname(np2_main_disk_images_paths[np2_main_disk_images_count], name, MAX_PATH);
			++np2_main_disk_images_count;
		}
	}
	file_close(stream);
}

static int configure_path(const char *config) {
	modulefile[0] = '\0';
	if (config) {
		if (!*config || strlen(config) >= sizeof(modulefile))
			return SDL_SetError("Invalid configuration file path.");
		file_cpyname(modulefile, config, NELEMENTS(modulefile));
#if defined(_WINDOWS)
		for (char *p = modulefile; *p; ++p) {
			if (*p == '/')
				*p = OEMPATHDIVC;
		}
#endif
		if (file_attr(modulefile) & FILEATTR_DIRECTORY)
			return SDL_SetError("Expected a configuration file: %s", modulefile);
		FILEH file = file_open_rb(modulefile);
		if (!file)
			return SDL_SetError("Cannot read configuration file: %s", modulefile);
		file_close(file);
		file_setcd(modulefile);
		file_cpyname(np2cfg.biospath, modulefile, NELEMENTS(np2cfg.biospath));
		file_cutname(np2cfg.biospath);
		return 1;
	}

#if defined(_WINDOWS)
	file_cpyname(np2cfg.biospath, ".\\", NELEMENTS(np2cfg.biospath));
#else
	const char *base = getenv("XDG_CONFIG_HOME");
	const char *suffix = "/";
	if (!base || *base != '/') {
		base = getenv("HOME");
		suffix = "/.config/";
	}
	if (!base || !*base)
		return SDL_SetError("Set HOME or XDG_CONFIG_HOME to locate the configuration.");
	int length =
	    SDL_snprintf(np2cfg.biospath, sizeof(np2cfg.biospath), "%s%s%s/", base, suffix, appname);
	if (length < 0 || (size_t)length >= sizeof(np2cfg.biospath))
		return SDL_SetError("Configuration directory path is too long.");
#endif
	file_setcd(np2cfg.biospath);
	return np2_sdl_default_config(np2cfg.biospath);
}

static int is_config_option(const char *arg) {
	return !milstr_cmp(arg, "-c") || !milstr_cmp(arg, "--config");
}

static void configure_media(int argc, char **argv, const char *base_dir) {
	int i, j, imagetype;
	int setmedia = 0, drvhddSCSI = 0;
	OEMCHAR fullpath[MAX_PATH];
	const OEMCHAR *ext;

	np2_main_disk_images_count = 0;
	np2_main_cd_images_count = 0;
	for (i = 0; i < NELEMENTS(np2_main_cd_drv); ++i)
		np2_main_cd_drv[i] = 0xF;
	for (i = 1; i < argc; i++) {
		if (is_config_option(argv[i])) {
			++i;
			continue;
		}
		const char *path = argv[i];
		size_t length = strlen(path);
		if (length < 5)
			continue;
		char unquoted[MAX_PATH];
		if (path[0] == '"' && path[length - 1] == '"') {
			if (length - 2 >= sizeof(unquoted))
				continue;
			memcpy(unquoted, path + 1, length - 2);
			unquoted[length - 2] = '\0';
			path = unquoted;
		}

		imagetype = IMAGETYPE_UNKNOWN;
		np2_main_getfullpath(fullpath, path, base_dir);
		if (OEMSTRLEN(fullpath) < 4)
			continue;
		ext = fullpath + (OEMSTRLEN(fullpath) - 4);

		if(milstr_cmp(ext, ".m3u") == 0) {
			imagetype = IMAGETYPE_OTHER;
			read_playlist(fullpath);
		}

		if(np2_isfdimage(fullpath, OEMSTRLEN(fullpath))) {
			imagetype = IMAGETYPE_FDD;
			if (np2_main_disk_images_count >= NELEMENTS(np2_main_disk_images_paths))
				continue;
			milstr_ncpy(np2_main_disk_images_paths[np2_main_disk_images_count], fullpath, MAX_PATH);
			np2_main_disk_images_count++;
		}

#if defined(SUPPORT_IDEIO) || defined(SUPPORT_SASI) || defined(SUPPORT_SCSI)
		if(imagetype == IMAGETYPE_UNKNOWN) {
#if defined(SUPPORT_IDEIO) || defined(SUPPORT_SASI)
			if      (milstr_cmp(ext, ".hdi") == 0) imagetype = IMAGETYPE_SASI_IDE;  // SASI/IDE
			else if (milstr_cmp(ext, ".thd") == 0) imagetype = IMAGETYPE_SASI_IDE;
			else if (milstr_cmp(ext, ".nhd") == 0) imagetype = IMAGETYPE_SASI_IDE;
			else if (milstr_cmp(ext, ".vhd") == 0) imagetype = IMAGETYPE_SASI_IDE;
			else if (milstr_cmp(ext, ".sln") == 0) imagetype = IMAGETYPE_SASI_IDE;
			else if (milstr_cmp(ext, ".iso") == 0) imagetype = IMAGETYPE_SASI_IDE_CD;  // SASI/IDE CD
			else if (milstr_cmp(ext, ".cue") == 0) imagetype = IMAGETYPE_SASI_IDE_CD;
			else if (milstr_cmp(ext, ".ccd") == 0) imagetype = IMAGETYPE_SASI_IDE_CD;
			else if (milstr_cmp(ext, ".mds") == 0) imagetype = IMAGETYPE_SASI_IDE_CD;
			else if (milstr_cmp(ext, ".nrg") == 0) imagetype = IMAGETYPE_SASI_IDE_CD;
#endif
#if defined(SUPPORT_SCSI)
			if      (milstr_cmp(ext, ".hdd") == 0) imagetype = IMAGETYPE_SCSI;  // SCSI
			else if (milstr_cmp(ext, ".hdn") == 0) imagetype = IMAGETYPE_SCSI;
#endif
			switch (imagetype) {
#if defined(SUPPORT_IDEIO) || defined(SUPPORT_SASI)
			case IMAGETYPE_SASI_IDE:
				for(j = 0; j < 4; j++) {
					if(np2cfg.idetype[j] == SXSIDEV_HDD) {
						if(!(setmedia & (1 << j))) {
							milstr_ncpy(np2cfg.sasihdd[j], fullpath, MAX_PATH);
							setmedia |= 1 << j;
							break;
						}
					}
				}
				break;
			case IMAGETYPE_SASI_IDE_CD:
				if (np2_main_cd_images_count < NELEMENTS(np2_main_cd_images_paths)) {
					milstr_ncpy(np2_main_cd_images_paths[np2_main_cd_images_count], fullpath, MAX_PATH);
					for(j = 0; j < 4; j++) {
						if(np2cfg.idetype[j] == SXSIDEV_CDROM) {
							if(!(setmedia & (1 << j))) {
								np2_main_cd_drv[np2_main_cd_images_count] = j;
								setmedia |= 1 << j;
							}
							break;
						}
					}
					np2_main_cd_images_count++;
				}
				break;
#endif
#if defined(SUPPORT_SCSI)
			case IMAGETYPE_SCSI:
				if(drvhddSCSI < 4) {
					milstr_ncpy(np2cfg.scsihdd[drvhddSCSI], fullpath, MAX_PATH);
					drvhddSCSI++;
				}
				break;
#endif
			}
		}
#endif
	}
}

int np2_sdl_load_config(const char *config, char *base_dir) {
	static NP2CFG defaults;
	static NP2OSCFG os_defaults;
	static BOOL have_defaults;

	if (!have_defaults) {
		defaults = np2cfg;
		os_defaults = np2oscfg;
		have_defaults = TRUE;
	} else {
		np2cfg = defaults;
		np2oscfg = os_defaults;
	}
#if defined(NP2_HOST_SHARED)
	fontmng_setdeffontname("./default.ttf");
#endif
	if (!configure_path(config))
		return 0;
	if (base_dir)
		file_cpyname(base_dir, np2cfg.biospath, MAX_PATH);
	initload();
	return 1;
}

int np2_sdl_configure(const char *config, int argc, char **argv) {
	OEMCHAR base_dir[MAX_PATH];
	OEMCHAR fullpath[MAX_PATH];
	FILEH fcheck;
	if (!np2_sdl_load_config(config, base_dir))
		return 0;
#if defined(SUPPORT_WAB)
	wabwin_readini();
#endif // defined(SUPPORT_WAB)

	mmxflag = havemmx() ? 0 : MMXFLAG_NOTSUPPORT;

#if defined(SUPPORT_CL_GD5430)
	draw32bit = np2cfg.usegd5430;
#endif

	OEMSNPRINTF(fullpath, sizeof(fullpath), OEMTEXT("%sdefault.ttf"), np2cfg.biospath);
	fcheck = file_open_rb(fullpath);
	if (fcheck != NULL) {
		file_close(fcheck);
		fontmng_setdeffontname(fullpath);
	}
	configure_media(argc, argv, base_dir);
	return 1;
}

#if !defined(NP2_HOST_SHARED)
int np2_main(int argc, char *argv[]) {
	const char *config = NULL;
	int32_t result;
	int status;
	int pos = 1;

	while (pos < argc) {
		const char *p = argv[pos++];
		if ((!milstr_cmp(p, "-h")) || (!milstr_cmp(p, "--help"))) {
			usage(argv[0]);
			return SUCCESS;
		} else if (!milstr_cmp(p, "--list-joysticks")) {
			return joymng_list();
#if !defined(NOSOUND)
		} else if (!milstr_cmp(p, "--list-audio-devices")) {
			return list_audio_devices();
#endif
		} else if (is_config_option(p)) {
			if (pos == argc) {
				fprintf(stderr, "Missing configuration file path.\n");
				return FAILURE;
			}
			config = argv[pos++];
		}
	}

	if (np2_sdl_start(config, argc, argv) != NP2_HOST_OK) {
		fprintf(stderr, "%s\n", np2_host_error());
		SDL_Quit();
		return FAILURE;
	}
#if defined(SUPPORT_RESUME)
	if (np2oscfg.resume && flagload(str_sav, str_resume, FALSE) == DID_CANCEL) {
		np2_host_close();
		SDL_Quit();
		return FAILURE;
	}
#endif
	if (np2_main_cd_images_count && np2_main_cd_drv[0] != 0xF)
		sxsi_devopen(np2_main_cd_drv[0], np2_main_cd_images_paths[0]);
	for (unsigned i = 0; i < np2_main_disk_images_count && i < 2; ++i)
		diskdrv_setfdd(i, np2_main_disk_images_paths[i], 0);

	do {
		result = np2_host_step();
		if (result == NP2_HOST_WAIT)
			taskmng_sleep(1);
	} while (result == NP2_HOST_OK || result == NP2_HOST_WAIT);

	status = result == NP2_HOST_EXIT ? SUCCESS : FAILURE;
	np2_session_finish();
#if defined(SUPPORT_RESUME)
	if (np2oscfg.resume) {
		if (flagsave(str_sav) != STATFLAG_SUCCESS) {
			fprintf(stderr, "Cannot save the resume state.\n");
			status = FAILURE;
		}
	} else {
		flagdelete(str_sav);
	}
#endif
	np2_host_close();
#if defined(SUPPORT_WAB)
	np2wabcfg.readonly = np2oscfg.readonly;
	wabwin_writeini();
#endif
	SDL_Quit();
	return status;
}
#endif

int mmxflag;

int
havemmx(void)
{
#if !defined(GCC_CPU_ARCH_IA32)
	return 0;
#else
	int rv;

#if defined(GCC_CPU_ARCH_AMD64) || defined(__ANDROID__)
	rv = 1;
#else
	asm volatile (
		"pushf;"
		"popl	%%eax;"
		"movl	%%eax, %%edx;"
		"xorl	$0x00200000, %%eax;"
		"pushl	%%eax;"
		"popf;"
		"pushf;"
		"popl	%%eax;"
		"subl	%%edx, %%eax;"
		"je	.nocpuid;"
		"xorl	%%eax, %%eax;"
		"incl	%%eax;"
		"pushl	%%ebx;"
		"cpuid;"
		"popl	%%ebx;"
		"movl	%%edx, %0;"
		"andl	$0x00800000, %0;"
	".nocpuid:"
		: "=a" (rv));
#endif /* GCC_CPU_ARCH_AMD64 */
	return rv;
#endif /* GCC_CPU_ARCH_IA32 */
}
