#include <compiler.h>

#include <np2.h>
#include <dosio.h>
#include <ini.h>
#include "host_internal.h"
#include <pccore.h>
#include <common/profile.h>
#include <common/strres.h>
#if defined(SUPPORT_BMS)
#include <devices/io/bmsio.h>
#endif
#if defined(SUPPORT_CL_GD5430)
#include <video/wab/cirrus_vga_extern.h>
#endif

#include <commng.h>
#include <joymng.h>
#include "kbdmng.h"
#include <soundmng.h>


typedef struct {
	const OEMCHAR	*title;
	INITBL			*tbl;
	INITBL			*tblterm;
	UINT			count;
} _INIARG, *INIARG;


static BOOL
inigetbmp(const UINT8 *ptr, UINT pos)
{

	return ((ptr[pos >> 3] >> (pos & 7)) & 1);
}

static void
inisetbmp(UINT8 *ptr, UINT pos, BOOL set)
{
	UINT8 bit;

	ptr += (pos >> 3);
	bit = 1 << (pos & 7);
	if (set) {
		*ptr |= bit;
	} else {
		*ptr &= ~bit;
	}
}

static void
inirdargu32(const char *src, INITBL *ini)
{
	uint32_t *dst;
	int dsize;
	int i;
	char c;

	dst = (uint32_t *)ini->value;
	dsize = ini->arg;

	for (i = 0; i < dsize; i++) {
		while (*src == ' ') {
			src++;
		}
		if (*src == '\0') {
			break;
		}
		dst[i] = (uint32_t)milstr_solveINT(src);
		while (*src != '\0') {
			c = *src++;
			if (c == ',') {
				break;
			}
		}
	}
}

static void
iniwrsetargu32(char *work, int size, INITBL *ini)
{
	char tmp[256];
	const uint32_t *ptr;
	UINT arg;
	UINT i;

	ptr = (uint32_t *)(ini->value);
	arg = ini->arg;
	for (i = 0; i < arg; i++) {
		snprintf(tmp, sizeof(tmp), "%u%s", (unsigned)ptr[i], i + 1 == arg ? "" : ",");
		milstr_ncat(work, tmp, size);
	}
}

static void
inirdargs16(const OEMCHAR *src, INITBL *ini)
{
	SINT16 *dst;
	int dsize;
	int i;
	OEMCHAR c;

	dst = (SINT16 *)ini->value;
	dsize = ini->arg;

	for (i = 0; i < dsize; i++) {
		while (*src == ' ') {
			src++;
		}
		if (*src == '\0') {
			break;
		}
		dst[i] = (SINT16)milstr_solveINT(src);
		while (*src != '\0') {
			c = *src++;
			if (c == ',') {
				break;
			}
		}
	}
}

static void
inirdargh8(const OEMCHAR *src, INITBL *ini)
{
	UINT8 *dst;
	int dsize;
	int i;
	UINT8 val;
	BOOL set;
	OEMCHAR c;

	dst = (UINT8 *)ini->value;
	dsize = ini->arg;

	for (i=0; i<dsize; i++) {
		val = 0;
		set = FALSE;
		while(*src == ' ') {
			src++;
		}
		while(1) {
			c = *src;
			if ((c == '\0') || (c == ' ')) {
				break;
			}
			else if ((c >= '0') && (c <= '9')) {
				val <<= 4;
				val += c - '0';
				set = TRUE;
			}
			else {
				c |= 0x20;
				if ((c >= 'a') && (c <= 'f')) {
					val <<= 4;
					val += c - 'a' + 10;
					set = TRUE;
				}
			}
			src++;
		}
		if (set == FALSE) {
			break;
		}
		dst[i] = val;
	}
}

/* ----- user */

static void
inirdbyte3(const OEMCHAR *src, INITBL *ini)
{
	UINT i;

	for (i = 0; i < 3; i++) {
		if (src[i] == '\0') {
			break;
		}
		if ((((src[i] - '0') & 0xff) < 9) ||
		    (((src[i] - 'A') & 0xdf) < 26)) {
			((UINT8 *)ini->value)[i] = src[i];
		}
	}
}

static void
inirdkb(const OEMCHAR *src, INITBL *ini)
{

	if ((!milstr_extendcmp(src, "DOS"))
	 || (!milstr_cmp(src, "JIS"))
	 || (!milstr_cmp(src, "106"))
	 || (!milstr_cmp(src, "JP"))
	 || (!milstr_cmp(src, "PCAT"))
	 || (!milstr_cmp(src, "AT"))) {
		*(UINT8 *)ini->value = KEY_KEY106;
	} else if ((!milstr_extendcmp(src, "KEY101"))
	        || (!milstr_cmp(src, "ASCII"))
	        || (!milstr_cmp(src, "EN"))
	        || (!milstr_cmp(src, "US"))
	        || (!milstr_cmp(src, "101"))) {
		*(UINT8 *)ini->value = KEY_KEY101;
	}
}

static void
inirdsnddrv(const OEMCHAR *src, INITBL *ini)
{

	*(UINT8 *)ini->value = snddrv_drv2num(src);
}

static void
inirdinterp(const OEMCHAR *src, INITBL *ini)
{

	if (!milstr_cmp(src, "NEAREST")) {
		*(UINT8 *)ini->value = INTERP_NEAREST;
	} else if (!milstr_cmp(src, "TILES")) {
		*(UINT8 *)ini->value = INTERP_TILES;
	} else if (!milstr_cmp(src, "HYPER")) {
		*(UINT8 *)ini->value = INTERP_HYPER;
	} else {
		*(UINT8 *)ini->value = INTERP_BILINEAR;
	}
}

static void update_iniread_flag(const INITBL *p);

static BRESULT
inireadcb(void *arg, const OEMCHAR *para, const OEMCHAR *key, const OEMCHAR *data)
{
	OEMCHAR work[512];
	INITBL *p;
	BOOL rv;

	if (arg == NULL) {
		return(FAILURE);
	}
	if (milstr_cmp(para, ((INIARG)arg)->title)) {
		return(SUCCESS);
	}
	p = ((INIARG)arg)->tbl;
	while (p < ((INIARG)arg)->tblterm) {
		if (!milstr_cmp(key, p->item)) {
			rv = TRUE;
			switch (p->itemtype & INITYPE_MASK) {
			case INITYPE_STR:
				milstr_ncpy((OEMCHAR *)p->value, data, p->arg);
				break;

			case INITYPE_BOOL:
				*((UINT8 *)p->value) = (!milstr_cmp(data, str_true))?1:0;
				break;

			case INITYPE_BITMAP:
				inisetbmp((UINT8 *)p->value, p->arg, milstr_cmp(data, str_true) == 0);
				break;

			case INITYPE_ARGU32:
				milstr_ncpy(work, data, 512);
				inirdargu32(work, p);
				break;

			case INITYPE_ARGS16:
				milstr_ncpy(work, data, 512);
				inirdargs16(work, p);
				break;

			case INITYPE_ARGH8:
				milstr_ncpy(work, data, 512);
				inirdargh8(work, p);
				break;

			case INITYPE_SINT8:
			case INITYPE_UINT8:
				*((UINT8 *)p->value) = (UINT8)milstr_solveINT(data);
				break;

			case INITYPE_SINT16:
			case INITYPE_UINT16:
				*((UINT16 *)p->value) = (UINT16)milstr_solveINT(data);
				break;

			case INITYPE_SINT32:
			case INITYPE_UINT32:
				*((UINT32 *)p->value) = (UINT32)milstr_solveINT(data);
				break;

			case INITYPE_SINT64: {
				char* end;
				SINT64 offset = SDL_strtoll(data, &end, 10);
				/* The PC-98 calendar has a 100-year range. */
				if(end != data && !*end && offset >= -3162240000LL && offset <= 3162240000LL) {
					*((SINT64*)p->value) = offset;
				}
				break;
			}

			case INITYPE_HEX8:
				*((UINT8 *)p->value) = (UINT8)milstr_solveHEX(data);
				break;

			case INITYPE_HEX16:
				*((UINT16 *)p->value) = (UINT16)milstr_solveHEX(data);
				break;

			case INITYPE_HEX32:
				*((UINT32 *)p->value) = (UINT32)milstr_solveHEX(data);
				break;

			case INITYPE_BYTE3:
				milstr_ncpy(work, data, 512);
				inirdbyte3(work, p);
				break;

			case INITYPE_KB:
				milstr_ncpy(work, data, 512);
				inirdkb(work, p);
				break;

			case INITYPE_SNDDRV:
				milstr_ncpy(work, data, 512);
				inirdsnddrv(work, p);
				break;

			case INITYPE_INTERP:
				milstr_ncpy(work, data, 512);
				inirdinterp(work, p);
				break;

			default:
				rv = FALSE;
				break;
			}
			if (rv) {
				update_iniread_flag(p);
			}
		}
		p++;
	}
	return(SUCCESS);
}

void
ini_read(const OEMCHAR *path, const OEMCHAR *title, const INITBL *tbl, UINT count)
{
	_INIARG	iniarg;

	if (path == NULL) {
		return;
	}
	iniarg.title = title;
	iniarg.tbl = (INITBL *)tbl;
	iniarg.tblterm = (INITBL *)(tbl + count);
	profile_enum(path, &iniarg, inireadcb);
}


static void
iniwrsetstr(OEMCHAR *work, int size, const OEMCHAR *ptr)
{
	UINT	i;
	OEMCHAR	c;

	if (ptr[0] == ' ') {
		goto iwss_extend;
		
	}
	i = (UINT)strlen(ptr);
	if ((i) && (ptr[i-1] == ' ')) {
		goto iwss_extend;
	}
	while(i > 0) {
		i--;
		if (ptr[i] == '\"') {
			goto iwss_extend;
		}
	}
	milstr_ncpy(work, ptr, size);
	return;

iwss_extend:
	if (size > 3) {
		size -= 3;
		*work++ = '\"';
		while(size > 0) {
			size--;
			c = *ptr++;
			if (c == '\"') {
				if (size > 0) {
					size--;
					work[0] = c;
					work[1] = c;
					work += 2;
				}
			}
			else {
				*work++ = c;
			}
		}
		work[0] = '\"';
		work[1] = '\0';
	}
}

static void iniwrsetarg8(OEMCHAR *work, int size, const UINT8 *values, UINT count) {
	OEMCHAR byte_text[4];
	work[0] = '\0';
	for (UINT i = 0; i < count; ++i) {
		SDL_snprintf(byte_text, sizeof(byte_text), i ? " %02x" : "%02x", (unsigned)values[i]);
		milstr_ncat(work, byte_text, size);
	}
}

static const OEMCHAR *
iniwrinterp(UINT8 interp)
{

	if (interp == INTERP_NEAREST)
		return OEMTEXT("NEAREST");
	else if (interp == INTERP_TILES)
		return OEMTEXT("TILES");
	else if (interp == INTERP_HYPER)
		return OEMTEXT("HYPER");
	else
		return OEMTEXT("BILINEAR");
}

static BOOL read_iniread_flag(const INITBL *p);

void
ini_write(const OEMCHAR *path, const OEMCHAR *title, const INITBL *tbl, UINT count)
{
	OEMCHAR	work[512];
	INITBL	*p;
	INITBL	*pterm;
	FILEH	fh;
	BRESULT	set;

	fh = file_create(path);
	if (fh == FILEH_INVALID) {
		return;
	}
	milstr_ncpy(work, "[", sizeof(work));
	milstr_ncat(work, title, sizeof(work));
	milstr_ncat(work, "]\n", sizeof(work));
	file_write(fh, work, (UINT)strlen(work));

	p = (INITBL*)tbl;
	pterm = (INITBL*)tbl + count;
	while (p < pterm) {
		if (!(p->itemtype & INIFLAG_RO) || read_iniread_flag(p)) {
			work[0] = '\0';
			set = SUCCESS;
			switch (p->itemtype & INITYPE_MASK) {
			case INITYPE_STR:
				iniwrsetstr(work, sizeof(work), (OEMCHAR *)p->value);
				break;

			case INITYPE_BOOL:
				milstr_ncpy(work, (*((UINT8 *)p->value))?str_true:str_false,
																sizeof(work));
				break;

			case INITYPE_BITMAP:
				milstr_ncpy(work, inigetbmp((UINT8 *)p->value, p->arg) ? str_true : str_false, sizeof(work));
				break;

			case INITYPE_ARGU32:
				iniwrsetargu32(work, sizeof(work), (INITBL *)p);
				break;

			case INITYPE_ARGH8:
				iniwrsetarg8(work, sizeof(work), (const UINT8 *)p->value, p->arg);
				break;

			case INITYPE_SINT8:
				OEMSNPRINTF(work, sizeof(work), str_d, *((SINT8 *)p->value));
				break;

			case INITYPE_SINT16:
				OEMSNPRINTF(work, sizeof(work), str_d, *((SINT16 *)p->value));
				break;

			case INITYPE_SINT32:
				OEMSNPRINTF(work, sizeof(work), str_d, *((SINT32 *)p->value));
				break;

			case INITYPE_SINT64:
				SDL_snprintf(work, sizeof(work), "%lld", (long long)*((SINT64*)p->value));
				break;

			case INITYPE_UINT8:
				OEMSNPRINTF(work, sizeof(work), str_u, *((UINT8 *)p->value));
				break;

			case INITYPE_UINT16:
				OEMSNPRINTF(work, sizeof(work), str_u, *((UINT16 *)p->value));
				break;

			case INITYPE_UINT32:
				OEMSNPRINTF(work, sizeof(work), str_u, *((UINT32 *)p->value));
				break;

			case INITYPE_UINT64:
				OEMSNPRINTF(work, sizeof(work), str_u, *((UINT64 *)p->value));
				break;

			case INITYPE_HEX8:
				OEMSNPRINTF(work, sizeof(work), str_x, *((UINT8 *)p->value));
				break;

			case INITYPE_HEX16:
				OEMSNPRINTF(work, sizeof(work), str_x, *((UINT16 *)p->value));
				break;

			case INITYPE_HEX32:
				OEMSNPRINTF(work, sizeof(work), str_x, *((UINT32 *)p->value));
				break;

			case INITYPE_HEX64:
				OEMSNPRINTF(work, sizeof(work), str_x, *((UINT64 *)p->value));
				break;

			case INITYPE_KB:
				if (*(UINT8 *)p->value == KEY_KEY101)
					milstr_ncpy(work, OEMTEXT("101"), sizeof(work));
				else
					milstr_ncpy(work, OEMTEXT("106"), sizeof(work));
				break;

			case INITYPE_SNDDRV:
				OEMSNPRINTF(work, sizeof(work), OEMTEXT("%s"), snddrv_num2drv(*(UINT8 *)p->value));
				break;

			case INITYPE_INTERP:
				OEMSNPRINTF(work, sizeof(work), OEMTEXT("%s"), iniwrinterp(*(UINT8 *)p->value));
				break;

			default:
				set = FAILURE;
				break;
			}
			if (set == SUCCESS) {
				file_write(fh, p->item, (UINT)OEMSTRLEN(p->item));
				file_write(fh, " = ", 3);
				file_write(fh, work, (UINT)OEMSTRLEN(work));
				file_write(fh, "\n", 1);
			}
		}
		p++;
	}
	file_close(fh);
}

#if defined(CPUCORE_IA32)
static const OEMCHAR ini_title[] = OEMTEXT("NekoProject21kai");
static const OEMCHAR inifile[] = OEMTEXT("np21kai.cfg");
#else
static const OEMCHAR ini_title[] = OEMTEXT("NekoProjectIIkai");
static const OEMCHAR inifile[] = OEMTEXT("np2kai.cfg");
#endif

enum {
	INIRO_STR	= INIFLAG_RO | INITYPE_STR,
	INIRO_BOOL	= INIFLAG_RO | INITYPE_BOOL,
	INIRO_BITMAP	= INIFLAG_RO | INITYPE_BITMAP,
	INIRO_UINT8	= INIFLAG_RO | INITYPE_UINT8,
	INIRO_HEX8	= INIFLAG_RO | INITYPE_HEX8,
	INIMAX_UINT8	= INIFLAG_MAX | INITYPE_UINT8,
	INIAND_UINT8	= INIFLAG_AND | INITYPE_UINT8,
	INIROMAX_SINT32	= INIFLAG_RO | INIFLAG_MAX | INITYPE_SINT32,
	INIROAND_HEX32	= INIFLAG_RO | INIFLAG_AND | INITYPE_HEX32,

	INIRO_BYTE3	= INIFLAG_RO | INITYPE_BYTE3,
	INIRO_KB	= INIFLAG_RO | INITYPE_KB
};

// clang-format off
static const INITBL iniitem[] = {
	{OEMTEXT("FDfolder"), INITYPE_STR,	fddfolder,		MAX_PATH},
	{OEMTEXT("HDfolder"), INITYPE_STR,	hddfolder,		MAX_PATH},
	{OEMTEXT("bmap_Dir"), INITYPE_STR,	bmpfilefolder,		MAX_PATH},
	{OEMTEXT("bmap_Num"), INITYPE_UINT32,	&bmpfilenumber,		0},
	{OEMTEXT("fontfile"), INITYPE_STR,	np2cfg.fontfile,	MAX_PATH},
	{OEMTEXT("biospath"), INIRO_STR,		np2cfg.biospath,	MAX_PATH},
#if defined(SUPPORT_HOSTDRV)
	{OEMTEXT("use_hdrv"), INITYPE_BOOL,	&np2cfg.hdrvenable,	0},
	{OEMTEXT("hdrvroot"), INITYPE_STR,	np2cfg.hdrvroot,	MAX_PATH},
	{OEMTEXT("hdrv_acc"), INITYPE_UINT8,	&np2cfg.hdrvacc,	0},
#endif
#if defined(SUPPORT_HOSTDRVNT)
	{OEMTEXT("usehdrvn"), INITYPE_BOOL,	&np2cfg.hdrvntenable,	0},
#endif

	{OEMTEXT("pc_model"), INITYPE_STR,	np2cfg.model,		sizeof(np2cfg.model)},

	{OEMTEXT("clk_base"), INITYPE_UINT32,	&np2cfg.baseclock,	0},
	{OEMTEXT("clk_mult"), INITYPE_UINT32,	&np2cfg.multiple,	0},

	{OEMTEXT("DIPswtch"), INITYPE_ARGH8,	np2cfg.dipsw,		3},
	{OEMTEXT("MEMswtch"), INITYPE_ARGH8,	np2cfg.memsw,		8},
#if defined(SUPPORT_LARGE_MEMORY)
	{OEMTEXT("ExMemory"), INITYPE_UINT16,	&np2cfg.EXTMEM,		13},
#else
	{OEMTEXT("ExMemory"), INIMAX_UINT8,	&np2cfg.EXTMEM,		13},
#endif
	{OEMTEXT("ITF_WORK"), INIRO_BOOL,	&np2cfg.ITF_WORK,	0},

#if defined(NP2_HOST_SHARED)
	{OEMTEXT("SVFDFILE"), INITYPE_BOOL,	&np2cfg.savefddfile,	0},
	{OEMTEXT("FDD1FILE"), INITYPE_STR,	np2cfg.fddfile[0],	MAX_PATH},
	{OEMTEXT("FDD2FILE"), INITYPE_STR,	np2cfg.fddfile[1],	MAX_PATH},
	{OEMTEXT("FDD3FILE"), INITYPE_STR, np2cfg.fddfile[2], MAX_PATH},
	{OEMTEXT("FDD4FILE"), INITYPE_STR, np2cfg.fddfile[3], MAX_PATH},
#endif
	{OEMTEXT("HDD1FILE"), INITYPE_STR,	np2cfg.sasihdd[0],	MAX_PATH},
	{OEMTEXT("HDD2FILE"), INITYPE_STR,	np2cfg.sasihdd[1],	MAX_PATH},
#if defined(SUPPORT_SCSI)
	{OEMTEXT("SCSIHDD0"), INITYPE_STR,	np2cfg.scsihdd[0],	MAX_PATH},
	{OEMTEXT("SCSIHDD1"), INITYPE_STR,	np2cfg.scsihdd[1],	MAX_PATH},
	{OEMTEXT("SCSIHDD2"), INITYPE_STR,	np2cfg.scsihdd[2],	MAX_PATH},
	{OEMTEXT("SCSIHDD3"), INITYPE_STR,	np2cfg.scsihdd[3],	MAX_PATH},
#endif
#if defined(SUPPORT_IDEIO)
	{OEMTEXT("HDD3FILE"), INIRO_STR,	np2cfg.sasihdd[2],	MAX_PATH},
	{OEMTEXT("HDD4FILE"), INIRO_STR,	np2cfg.sasihdd[3],	MAX_PATH},
#if defined(NP2_HOST_SHARED)
	{OEMTEXT("CD1_FILE"), INITYPE_STR,	np2cfg.idecd[0],	MAX_PATH},
	{OEMTEXT("CD2_FILE"), INITYPE_STR,	np2cfg.idecd[1],	MAX_PATH},
	{OEMTEXT("CD3_FILE"), INITYPE_STR,	np2cfg.idecd[2],	MAX_PATH},
	{OEMTEXT("CD4_FILE"), INITYPE_STR,	np2cfg.idecd[3],	MAX_PATH},
#endif
	{OEMTEXT("IDE1TYPE"), INIRO_UINT8,	&np2cfg.idetype[0],	0},
	{OEMTEXT("IDE2TYPE"), INIRO_UINT8,	&np2cfg.idetype[1],	0},
	{OEMTEXT("IDE3TYPE"), INIRO_UINT8,	&np2cfg.idetype[2],	0},
	{OEMTEXT("IDE4TYPE"), INIRO_UINT8,	&np2cfg.idetype[3],	0},
	{OEMTEXT("IDE_BIOS"), INIRO_BOOL,	&np2cfg.idebios,	0},
	{OEMTEXT("AIDEBIOS"), INIRO_BOOL,	&np2cfg.autoidebios,	0},
	{OEMTEXT("USECDECC"), INIRO_BOOL,	&np2cfg.usecdecc,	0},
	{OEMTEXT("IDERWAIT"), INITYPE_UINT32,	&np2cfg.iderwait,	0},
	{OEMTEXT("IDEWWAIT"), INITYPE_UINT32,	&np2cfg.idewwait,	0},
	{OEMTEXT("IDEMWAIT"), INITYPE_UINT32,	&np2cfg.idemwait,	0},
#endif
	{OEMTEXT("SampleHz"), INITYPE_UINT32,	&np2cfg.samplingrate,	0},
	{OEMTEXT("Latencys"), INITYPE_UINT16,	&np2cfg.delayms,	0},
	{OEMTEXT("SNDboard"), INITYPE_HEX8,	&np2cfg.SOUND_SW,	0},
	{OEMTEXT("BEEP_vol"), INIAND_UINT8,	&np2cfg.BEEP_VOL,	3},
	{OEMTEXT("xspeaker"), INIRO_BOOL,	&np2cfg.snd_x,		0},

	{OEMTEXT("SND14vol"), INITYPE_ARGH8,	np2cfg.vol14,		6},
//	{OEMTEXT("opt14BRD"), INITYPE_ARGH8,	np2cfg.snd14opt,	3},
	{OEMTEXT("opt26BRD"), INITYPE_HEX8,	&np2cfg.snd26opt,	0},
	{OEMTEXT("opt86BRD"), INITYPE_HEX8,	&np2cfg.snd86opt,	0},
	{OEMTEXT("optSPBRD"), INITYPE_HEX8,	&np2cfg.spbopt,		0},
	{OEMTEXT("optSPBVR"), INITYPE_HEX8,	&np2cfg.spb_vrc,	0},
	{OEMTEXT("optSPBVL"), INIMAX_UINT8,	&np2cfg.spb_vrl,	24},
	{OEMTEXT("optSPB_X"), INITYPE_BOOL,	&np2cfg.spb_x,		0},
	{OEMTEXT("USEMPU98"), INITYPE_BOOL,	&np2cfg.mpuenable,		0},
	{OEMTEXT("optMPU98"), INITYPE_HEX8,	&np2cfg.mpuopt,		0},
	{OEMTEXT("optMPUAT"), INITYPE_BOOL,	&np2cfg.mpu_at,		0},
#if defined(SUPPORT_SMPU98)
	{OEMTEXT("USE_SMPU"), INITYPE_BOOL,	&np2cfg.smpuenable,		0},
	{OEMTEXT("opt_SMPU"), INITYPE_HEX8,	&np2cfg.smpuopt,		0},
	{OEMTEXT("SMPUMUTB"), INITYPE_BOOL,	&np2cfg.smpumuteB,		0},
#endif
	{OEMTEXT("opt118io"), INITYPE_HEX16,	&np2cfg.snd118io,	0},
	{OEMTEXT("opt118id"), INITYPE_HEX8,	&np2cfg.snd118id,	0},
	{OEMTEXT("opt118dm"), INITYPE_UINT8,	&np2cfg.snd118dma,	0},
	{OEMTEXT("opt118if"), INITYPE_UINT8,	&np2cfg.snd118irqf,	0},
	{OEMTEXT("opt118ip"), INITYPE_UINT8,	&np2cfg.snd118irqp,	0},
	{OEMTEXT("opt118im"), INITYPE_UINT8,	&np2cfg.snd118irqm,	0},
	{OEMTEXT("opt118ro"), INITYPE_UINT8,	&np2cfg.snd118rom,	0},

	{OEMTEXT("optwssid"), INITYPE_HEX8,	&np2cfg.sndwssid,	0},
	{OEMTEXT("optwssdm"), INITYPE_UINT8,	&np2cfg.sndwssdma,	0},
	{OEMTEXT("optwssip"), INITYPE_UINT8,	&np2cfg.sndwssirq,	0},

	{OEMTEXT("optwsio"), INITYPE_HEX16,	&np2cfg.sndwsio,	0},
	{OEMTEXT("optwsdm"), INITYPE_UINT8,	&np2cfg.sndwsdma,	0},
	{OEMTEXT("optwsirq"), INITYPE_UINT8,	&np2cfg.sndwsirq,	0},
	{OEMTEXT("optwspnp"), INITYPE_BOOL,	&np2cfg.sndwspnp,	0},
	{OEMTEXT("optwspcm"), INITYPE_BOOL,	&np2cfg.sndwspcm,	0},

#if defined(SUPPORT_SOUND_SB16)
	{OEMTEXT("optsb16p"), INITYPE_HEX8,	&np2cfg.sndsb16io,	0},
	{OEMTEXT("optsb16d"), INITYPE_UINT8,	&np2cfg.sndsb16dma,	0},
	{OEMTEXT("optsb16i"), INITYPE_UINT8,	&np2cfg.sndsb16irq,	0},
	{OEMTEXT("optsb16A"), INITYPE_BOOL,	&np2cfg.sndsb16at,	0},
#endif	/* SUPPORT_SOUND_SB16 */

	{OEMTEXT("volume_F"), INIMAX_UINT8,	&np2cfg.vol_fm,		128},
	{OEMTEXT("volume_S"), INIMAX_UINT8,	&np2cfg.vol_ssg,	128},
	{OEMTEXT("volume_A"), INIMAX_UINT8,	&np2cfg.vol_adpcm,	128},
	{OEMTEXT("volume_P"), INIMAX_UINT8,	&np2cfg.vol_pcm,	128},
	{OEMTEXT("volume_R"), INIMAX_UINT8,	&np2cfg.vol_rhythm,	128},
	{OEMTEXT("DAVOLUME"), INIMAX_UINT8,	&np2cfg.davolume,	128},

#if defined(SUPPORT_FMGEN)
	{OEMTEXT("USEFMGEN"), INITYPE_BOOL,	&np2cfg.usefmgen,	0},
#endif	/* SUPPORT_FMGEN */

	{OEMTEXT("Seek_Snd"), INITYPE_BOOL,	&np2cfg.MOTOR,		0},
	{OEMTEXT("volume_M"), INIMAX_UINT8,	&np2cfg.vol_master,	100},
	{OEMTEXT("Seek_Vol"), INIMAX_UINT8,	&np2cfg.MOTORVOL,	100},
	{OEMTEXT("FDDSndVol"), INITYPE_UINT16,	&np2cfg.fddSndVol,	200},
	{OEMTEXT("BrdSndVol"), INITYPE_UINT16,	&np2cfg.boardSndVol,	200},

	{OEMTEXT("btnRAPID"), INITYPE_BOOL,	&np2cfg.BTN_RAPID,	0},
	{OEMTEXT("btn_MODE"), INITYPE_BOOL,	&np2cfg.BTN_MODE,	0},
	{OEMTEXT("MS_RAPID"), INITYPE_BOOL,	&np2cfg.MOUSERAPID,	0},

	{OEMTEXT("VRAMwait"), INITYPE_ARGH8,	np2cfg.wait,		6},
	{OEMTEXT("DispSync"), INITYPE_BOOL,	&np2cfg.DISPSYNC,	0},
	{OEMTEXT("Real_Pal"), INITYPE_BOOL,	&np2cfg.RASTER,		0},
	{OEMTEXT("RPal_tim"), INIMAX_UINT8,	&np2cfg.realpal,	64},
	{OEMTEXT("uPD72020"), INITYPE_BOOL,	&np2cfg.uPD72020,	0},
	{OEMTEXT("GRCG_EGC"), INIAND_UINT8,	&np2cfg.grcg,		3},
	{OEMTEXT("color16b"), INITYPE_BOOL,	&np2cfg.color16,	0},
	{OEMTEXT("skipline"), INITYPE_BOOL,	&np2cfg.skipline,	0},
	{OEMTEXT("skplight"), INITYPE_SINT16,	&np2cfg.skiplight,	0},
	{OEMTEXT("LCD_MODE"), INIAND_UINT8,	&np2cfg.LCD_MODE,	0x03},
	{OEMTEXT("BG_COLOR"), INIROAND_HEX32,	&np2cfg.BG_COLOR,	0xffffff},
	{OEMTEXT("FG_COLOR"), INIROAND_HEX32,	&np2cfg.FG_COLOR,	0xffffff},

	{OEMTEXT("pc9861_e"), INITYPE_BOOL,	&np2cfg.pc9861enable,	0},
	{OEMTEXT("pc9861_s"), INITYPE_ARGH8,	np2cfg.pc9861sw,	3},
	{OEMTEXT("pc9861_j"), INITYPE_ARGH8,	np2cfg.pc9861jmp,	6},

	{OEMTEXT("calendar"), INITYPE_BOOL,	&np2cfg.calendar,	0},
	{OEMTEXT("USE144FD"), INITYPE_BOOL,	&np2cfg.usefd144,	0},
	{OEMTEXT("FDDRIVE1"), INIRO_BITMAP,	&np2cfg.fddequip,	0},
	{OEMTEXT("FDDRIVE2"), INIRO_BITMAP,	&np2cfg.fddequip,	1},
	{OEMTEXT("FDDRIVE3"), INIRO_BITMAP,	&np2cfg.fddequip,	2},
	{OEMTEXT("FDDRIVE4"), INIRO_BITMAP,	&np2cfg.fddequip,	3},

#if defined(SUPPORT_BMS)
	{OEMTEXT("Use_BMS_"), INITYPE_BOOL,	&bmsiocfg.enabled,	0},
	{OEMTEXT("BMS_Port"), INITYPE_HEX16,	&bmsiocfg.port,		0},
	{OEMTEXT("BMS_Size"), INIMAX_UINT8,	&bmsiocfg.numbanks,	255},
#endif

#if defined(SUPPORT_NET)
	{OEMTEXT("NP2NETTAP"), INITYPE_STR,	np2cfg.np2nettap,	sizeof(np2cfg.np2nettap)},
	{OEMTEXT("NP2NETPMM"), INITYPE_BOOL,	&np2cfg.np2netpmm,	0},
#endif
#if defined(SUPPORT_LGY98)
	{OEMTEXT("USELGY98"), INITYPE_BOOL,	&np2cfg.uselgy98,	0},
	{OEMTEXT("LGY98_IO"), INITYPE_UINT16,	&np2cfg.lgy98io,	0},
	{OEMTEXT("LGY98IRQ"), INITYPE_UINT8,	&np2cfg.lgy98irq,	0},
	{OEMTEXT("LGY98MAC"), INITYPE_ARGH8,	np2cfg.lgy98mac,	6},
#endif
#if defined(SUPPORT_WAB)
	{OEMTEXT("WAB_ANSW"), INITYPE_UINT8,	&np2cfg.wabasw,		0},
#endif
#if defined(SUPPORT_CL_GD5430)
	{OEMTEXT("USE_CLGD"), INITYPE_BOOL,	&np2cfg.usegd5430,	0},
	{OEMTEXT("CLGDTYPE"), INITYPE_UINT16,	&np2cfg.gd5430type,	0x5B},
	{OEMTEXT("CLGDFCUR"), INITYPE_BOOL,	&np2cfg.gd5430fakecur,	0},
	{OEMTEXT("GDMELOFS"), INITYPE_UINT8,	&np2cfg.gd5430melofs,	CIRRUS_MELCOWAB_OFS_DEFAULT},
	{OEMTEXT("GANBBSEX"), INITYPE_BOOL,	&np2cfg.ga98nb_bigscrn_ex,	0},
#endif

#if defined(SUPPORT_WAB_NPDISP)
	{OEMTEXT("USENPDSP"), INITYPE_BOOL,	&np2cfg.usenpdisp,	0},
#endif
#if defined(SUPPORT_WAB_GA1280A)
	{OEMTEXT("USEGADSP"), INITYPE_BOOL,	&np2cfg.usega1280a,	0},
#endif
#if defined(SUPPORT_VGA_MODEX)
	{OEMTEXT("USEMODEX"), INITYPE_BOOL,	&np2cfg.usemodex,	0},
#endif
#if defined(SUPPORT_GPIB)
	{OEMTEXT("USE_GPIB"), INITYPE_BOOL,	&np2cfg.usegpib,	0},
	{OEMTEXT("GPIB_IRQ"), INITYPE_UINT8,	&np2cfg.gpibirq,	12},
	{OEMTEXT("GPIBMODE"), INITYPE_UINT8,	&np2cfg.gpibmode,	1},
	{OEMTEXT("GPIBADDR"), INITYPE_UINT8,	&np2cfg.gpibaddr,	0},
	{OEMTEXT("GPIBEXIO"), INITYPE_UINT8,	&np2cfg.gpibexio,	0},
#endif
#if defined(SUPPORT_PCI)
	{OEMTEXT("USE98PCI"), INITYPE_BOOL,	&np2cfg.usepci,	0},
	{OEMTEXT("PCI_PCMC"), INITYPE_UINT8,	&np2cfg.pci_pcmc,	0},
	{OEMTEXT("P_BIOS32"), INITYPE_BOOL,	&np2cfg.pci_bios32,	0},
#endif
	{OEMTEXT("TIMERFIX"), INITYPE_BOOL,	&np2cfg.timerfix,	0},

	{OEMTEXT("WINNTFIX"), INITYPE_BOOL,	&np2cfg.winntfix,	0},

	{OEMTEXT("SYSIOMSK"), INITYPE_HEX16,	&np2cfg.sysiomsk,	0},
	{OEMTEXT("MODELNUM"), INITYPE_HEX8,	&np2cfg.modelnum,	0},
	{OEMTEXT("USE_BIOS"), INITYPE_BOOL,	&np2cfg.usebios,	0},
	{OEMTEXT("BIOSIOEM"), INITYPE_BOOL,	&np2cfg.biosioemu,	0},
	{OEMTEXT("GDCWOVRG"), INITYPE_BOOL,	&np2cfg.gdcwovrg,	0},
	{OEMTEXT("USEPEGCP"), INITYPE_BOOL,	&np2cfg.usepegcplane,	0},
	{OEMTEXT("CDDTSKIP"), INITYPE_BOOL,	&np2cfg.cddtskip,	0},

	{OEMTEXT("MEMCHKMX"), INITYPE_UINT8,	&np2cfg.memchkmx,	0},
	{OEMTEXT("SBEEPLEN"), INITYPE_UINT8,	&np2cfg.sbeeplen,	0},
	{OEMTEXT("SBEEPADJ"), INITYPE_BOOL,	&np2cfg.sbeepadj,	0},
	
	{OEMTEXT("cpu_vend"), INITYPE_STR,	np2cfg.cpu_vendor_o,	15},
	{OEMTEXT("cpu_fami"), INITYPE_UINT32,	&np2cfg.cpu_family,	0},
	{OEMTEXT("cpu_mode"), INITYPE_UINT32,	&np2cfg.cpu_model,	0},
	{OEMTEXT("cpu_step"), INITYPE_UINT32,	&np2cfg.cpu_stepping,	0},
	{OEMTEXT("cpu_feat"), INITYPE_HEX32,	&np2cfg.cpu_feature,	0},
	{OEMTEXT("cpu_f_ex"), INITYPE_HEX32,	&np2cfg.cpu_feature_ex,	0},
	{OEMTEXT("cpu_bran"), INIRO_STR,		np2cfg.cpu_brandstring_o, 63},
	{OEMTEXT("cpu_brid"), INITYPE_HEX32,	&np2cfg.cpu_brandid,	0},
	{OEMTEXT("cpu_fecx"), INITYPE_HEX32,	&np2cfg.cpu_feature_ecx,	0},
	{OEMTEXT("cpu_fxcx"), INITYPE_HEX32,	&np2cfg.cpu_feature_ex_ecx,	0},
	{OEMTEXT("cpu_eflg"), INITYPE_HEX32,	&np2cfg.cpu_eflags_mask,	0},

	{OEMTEXT("FPU_TYPE"), INITYPE_UINT8,	&np2cfg.fpu_type,	0},
#if defined(SUPPORT_FAST_MEMORYCHECK)
	{OEMTEXT("memckspd"), INITYPE_UINT8,	&np2cfg.memcheckspeed,	0},
#endif
	{OEMTEXT("USERAM_D"), INITYPE_BOOL,	&np2cfg.useram_d,	0},
#if defined(SUPPORT_ASYNC_CPU)
	{OEMTEXT("ASYNCCPU"), INITYPE_BOOL,	&np2cfg.asynccpu,	0},
	{OEMTEXT("ASYNCLVL"), INITYPE_UINT8,	&np2cfg.asynclvl,	0},
#endif
	{OEMTEXT("CONSTTSC"), INITYPE_BOOL,	&np2cfg.consttsc,	0},
#if defined(SUPPORT_IDEIO)
	{OEMTEXT("IDEBADDR"), INIRO_HEX8,	&np2cfg.idebaddr,	0},
#endif
#if defined(SUPPORT_GAMEPORT)
	{OEMTEXT("GAMEPORT"), INITYPE_BOOL,	&np2cfg.gameport,	0},
	{OEMTEXT("ANLG_JOY"), INITYPE_BOOL,	&np2cfg.analogjoy,	0},
#endif
	{OEMTEXT("USEMOVCS"), INIRO_BOOL,	&np2cfg.allowMOVCS,	0},
	{OEMTEXT("USETHOOK"), INIRO_BOOL,	&np2cfg.usetexthook,	0},
	{OEMTEXT("RASCSI92"), INIRO_BOOL,	&np2cfg.rascsi92,	0},
	{OEMTEXT("NBEEPOFS"), INIRO_BOOL,	&np2cfg.nbeepofs,	0},
	{OEMTEXT("CAL_VOFS"), INITYPE_SINT64,	&np2cfg.cal_vofs,	0},
#if defined(SUPPORT_NP2SCSI)
	{OEMTEXT("USENP2ST"), INIRO_BOOL,	&np2cfg.usenp2stor,	0},
#endif
	{OEMTEXT("CPUSPEED"), INITYPE_UINT32,	&np2cfg.emuspeed,	0},
	{OEMTEXT("fontface"), INIRO_STR,		np2cfg.fontface, 255},
	{OEMTEXT("SLOWMOUS"), INIRO_BOOL,	&np2cfg.slowmous,	0},

	{OEMTEXT("keyboard"), INITYPE_KB,	&np2oscfg.KEYBOARD,	0},
	{OEMTEXT("KEY_MODE"), INITYPE_UINT8,	&np2cfg.KEY_MODE,	0},
	{OEMTEXT("XSHIFT"), INITYPE_UINT8,	&np2cfg.XSHIFT,		0},
	{OEMTEXT("usenlock"), INITYPE_BOOL,	&np2oscfg.usenumlock,	0},
	{OEMTEXT("F12_COPY"), INITYPE_UINT8,	&np2oscfg.f12copy,	0},
#if defined(NP2_HOST_SHARED)
	{OEMTEXT("SYSKHOOK"), INITYPE_BOOL, &np2oscfg.syskhook, 0},
#if defined(_WIN32)
	{OEMTEXT("RAWMOUSE"), INITYPE_BOOL, &np2oscfg.rawmouse, 0},
#endif
	{OEMTEXT("shortcut"), INITYPE_HEX8, &np2oscfg.shortcut, 0},
	{OEMTEXT("DRAGDROP"), INITYPE_BOOL, &np2oscfg.dragdrop, 0},
	{OEMTEXT("knjpaste"), INITYPE_UINT8, &np2oscfg.knjpaste, 0},
#endif
	{OEMTEXT("MOUSEMUL"), INITYPE_SINT16,	&np2oscfg.mousemul,	0},
	{OEMTEXT("MOUSEDIV"), INITYPE_SINT16,	&np2oscfg.mousediv,	0},
	{OEMTEXT("MOUSE_NC"), INITYPE_BOOL,	&np2oscfg.mouse_nc,	0},
	{OEMTEXT("WHEELACT"), INITYPE_UINT8,	&np2oscfg.wheelact,	0},
	{OEMTEXT("WHEELAC2"), INITYPE_UINT8,	&np2oscfg.wheelac2,	0},
	{OEMTEXT("Joystick"), INITYPE_BOOL,	&np2oscfg.JOYPAD1,	0},
	{OEMTEXT("Joy1_btn"), INITYPE_ARGH8,	np2oscfg.JOY1BTN,	JOY_NBUTTON},
	{OEMTEXT("Joy1_dev"), INITYPE_STR,	&np2oscfg.JOYDEV[0],	MAX_PATH},
	{OEMTEXT("Joy1amap"), INITYPE_ARGH8,	np2oscfg.JOYAXISMAP[0],	JOY_NAXIS},
	{OEMTEXT("Joy1bmap"), INITYPE_ARGH8,	np2oscfg.JOYBTNMAP[0],	JOY_NBUTTON},

	{OEMTEXT("mpu98port"), INIMAX_UINT8,	&np2oscfg.mpu.port,	COMPORT_MIDI},
	{OEMTEXT("mpu98dir"),  INITYPE_BOOL,	&np2oscfg.mpu.direct,	0},
	{OEMTEXT("mpu98map"), INITYPE_STR,	np2oscfg.mpu.mout,	MAX_PATH},
	{OEMTEXT("mpu98min"), INITYPE_STR,	np2oscfg.mpu.min,	MAX_PATH},
	{OEMTEXT("mpu98mdl"), INITYPE_STR,	np2oscfg.mpu.mdl,	64},
	{OEMTEXT("mpu98def"), INITYPE_STR,	np2oscfg.mpu.def,	MAX_PATH},

#if defined(SUPPORT_SMPU98)
	{OEMTEXT("smpuAmap"), INITYPE_STR,	np2oscfg.smpuA.mout,	MAX_PATH},
	{OEMTEXT("smpuAmin"), INITYPE_STR,	np2oscfg.smpuA.min,	MAX_PATH},
	{OEMTEXT("smpuAmdl"), INITYPE_STR,	np2oscfg.smpuA.mdl,	64},
	{OEMTEXT("smpuAdef"), INITYPE_STR,	np2oscfg.smpuA.def,	MAX_PATH},
	{OEMTEXT("smpuBmap"), INITYPE_STR,	np2oscfg.smpuB.mout,	MAX_PATH},
	{OEMTEXT("smpuBmin"), INITYPE_STR,	np2oscfg.smpuB.min,	MAX_PATH},
	{OEMTEXT("smpuBmdl"), INITYPE_STR,	np2oscfg.smpuB.mdl,	64},
	{OEMTEXT("smpuBdef"), INITYPE_STR,	np2oscfg.smpuB.def,	MAX_PATH},
#endif

	{OEMTEXT("com1port"), INIMAX_UINT8,	&np2oscfg.com[0].port,	COMPORT_MIDI},
	{OEMTEXT("com1dir"),  INITYPE_BOOL,	&np2oscfg.com[0].direct,	1},
	{OEMTEXT("com1para"), INITYPE_UINT8,	&np2oscfg.com[0].param,	0},
	{OEMTEXT("com1_bps"), INITYPE_UINT32,	&np2oscfg.com[0].speed,	0},
	{OEMTEXT("com1mmap"), INITYPE_STR,	np2oscfg.com[0].mout,	MAX_PATH},
	{OEMTEXT("com1mmdl"), INITYPE_STR,	np2oscfg.com[0].mdl,	64},
	{OEMTEXT("com1mdef"), INITYPE_STR,	np2oscfg.com[0].def,	MAX_PATH},

	{OEMTEXT("com2port"), INIMAX_UINT8,	&np2oscfg.com[1].port,	COMPORT_MIDI},
	{OEMTEXT("com2dir"),  INITYPE_BOOL,	&np2oscfg.com[1].direct,	1},
	{OEMTEXT("com2para"), INITYPE_UINT8,	&np2oscfg.com[1].param,	0},
	{OEMTEXT("com2_bps"), INITYPE_UINT32,	&np2oscfg.com[1].speed,	0},
	{OEMTEXT("com2mmap"), INITYPE_STR,	np2oscfg.com[1].mout,	MAX_PATH},
	{OEMTEXT("com2mmdl"), INITYPE_STR,	np2oscfg.com[1].mdl,	64},
	{OEMTEXT("com2mdef"), INITYPE_STR,	np2oscfg.com[1].def,	MAX_PATH},

	{OEMTEXT("com3port"), INIMAX_UINT8,	&np2oscfg.com[2].port,	COMPORT_MIDI},
	{OEMTEXT("com3dir"),  INITYPE_BOOL,	&np2oscfg.com[2].direct,	1},
	{OEMTEXT("com3para"), INITYPE_UINT8,	&np2oscfg.com[2].param,	0},
	{OEMTEXT("com3_bps"), INITYPE_UINT32,	&np2oscfg.com[2].speed,	0},
	{OEMTEXT("com3mmap"), INITYPE_STR,	np2oscfg.com[2].mout,	MAX_PATH},
	{OEMTEXT("com3mmdl"), INITYPE_STR,	np2oscfg.com[2].mdl,	64},
	{OEMTEXT("com3mdef"), INITYPE_STR,	np2oscfg.com[2].def,	MAX_PATH},

#if defined(SUPPORT_RESUME)
	{OEMTEXT("e_resume"), INITYPE_BOOL,	&np2oscfg.resume,	0},
#endif
#if defined(SUPPORT_STATSAVE)
	{OEMTEXT("STATSAVE"), INITYPE_BOOL,	&np2cfg.statsave,	0},
#endif

	{OEMTEXT("xrollkey"), INITYPE_BOOL,	&np2oscfg.xrollkey,	0},

	{OEMTEXT("snddev_n"), INITYPE_STR,	np2oscfg.sound_device,	MAX_PATH},
	{OEMTEXT("sounddrv"), INITYPE_SNDDRV,	&np2oscfg.snddrv,	0},
#if defined(_WIN32)
	{OEMTEXT("MIDIOUTd"), INITYPE_STR,	&np2oscfg.MIDIDEV[0],	MAX_PATH},
	{OEMTEXT("MIDIIN_d"), INITYPE_STR,	&np2oscfg.MIDIDEV[1],	MAX_PATH},
#if defined(SUPPORT_SMPU98)
	{OEMTEXT("MIDIOUAd"), INITYPE_STR,	&np2oscfg.MIDIDEVA[0],	MAX_PATH},
	{OEMTEXT("MIDIINAd"), INITYPE_STR,	&np2oscfg.MIDIDEVA[1],	MAX_PATH},
	{OEMTEXT("MIDIOUBd"), INITYPE_STR,	&np2oscfg.MIDIDEVB[0],	MAX_PATH},
	{OEMTEXT("MIDIINBd"), INITYPE_STR,	&np2oscfg.MIDIDEVB[1],	MAX_PATH},
#endif
	{OEMTEXT("MIDIWAIT"), INITYPE_UINT32,	&np2oscfg.MIDIWAIT,	0},
#endif	/* _WIN32 */

	{OEMTEXT("Fullscreen"), INITYPE_BOOL, &np2oscfg.fullscreen, 0},
	{OEMTEXT("Rotation"), INITYPE_UINT8, &np2oscfg.rotation, 0},
	{OEMTEXT("s_NOWAIT"), INITYPE_BOOL,		&np2oscfg.NOWAIT,		0},
	{OEMTEXT("SkpFrame"), INITYPE_UINT8,		&np2oscfg.DRAW_SKIP,	0},
	{OEMTEXT("DspClock"), INITYPE_UINT8, &np2oscfg.DISPCLK, 0},
	{OEMTEXT("CPUSTABF"), INITYPE_UINT16, &np2oscfg.cpustabf, 0},
	{OEMTEXT("jast_snd"), INITYPE_BOOL,	&np2oscfg.jastsnd,	0},
#if defined(NP2_HOST_SHARED)
	{OEMTEXT("PRNCAP"), INITYPE_BOOL, &np2oscfg.printer, 0},
	{OEMTEXT("backgrnd"), INITYPE_UINT8, &np2oscfg.background, 0},
	{OEMTEXT("thickfrm"), INITYPE_BOOL, &np2oscfg.thickframe, 0},
	{OEMTEXT("SVSCRMUL"), INITYPE_BOOL, &np2oscfg.svscrmul, 0},
	{OEMTEXT("SCRN_MUL"), INITYPE_UINT8, &np2oscfg.scrn_mul, 0},
	{OEMTEXT("WinWidth"), INITYPE_UINT16, &np2oscfg.winwidth, 0},
	{OEMTEXT("WinHeight"), INITYPE_UINT16, &np2oscfg.winheight, 0},
	{OEMTEXT("WindposX"), INITYPE_SINT32, &np2oscfg.winx, 0},
	{OEMTEXT("WindposY"), INITYPE_SINT32, &np2oscfg.winy, 0},
	{OEMTEXT("SVWINPOS"), INITYPE_BOOL, &np2oscfg.save_position, 0},
	{OEMTEXT("Win_Snap"), INITYPE_BOOL, &np2oscfg.winsnap, 0},
	{OEMTEXT("windtype"), INITYPE_UINT8, &np2oscfg.wintype, 0},
	{OEMTEXT("TopMost"), INITYPE_BOOL, &np2oscfg.topmost, 0},
	{OEMTEXT("toolwind"), INITYPE_BOOL, &np2oscfg.toolwin, 0},
	{OEMTEXT("keydispl"), INITYPE_BOOL, &np2oscfg.keydisp, 0},
	{OEMTEXT("skbdwind"), INITYPE_BOOL, &np2oscfg.skbdwin, 0},
#if defined(CPUCORE_IA32) && defined(SUPPORT_MEMDBG32)
	{OEMTEXT("mdbgwind"), INITYPE_BOOL, &np2oscfg.mdbgwin, 0},
#endif
	{OEMTEXT("keydmode"), INITYPE_UINT8, &np2oscfg.keydmode, 0},
#endif

#if defined(SUPPORT_VIDEOFILTER)
	{OEMTEXT("vf1_enable"), INITYPE_BOOL,   &np2cfg.vf1_enable,        0},
	{OEMTEXT("vf1_pcount"), INITYPE_UINT8,  &np2cfg.vf1_pcount,        3},
	{OEMTEXT("vf1_pno"),    INITYPE_UINT8,  &np2cfg.vf1_pno,           0},
	{OEMTEXT("vf1_p0_fc"),  INITYPE_UINT8,  &np2cfg.vf1_profile[0][0], 3},
	{OEMTEXT("vf1_p0_fno"), INITYPE_UINT8,  &np2cfg.vf1_profile[0][1], 2},
	{OEMTEXT("vf1_p0_p0"),  INITYPE_ARGU32, np2cfg.vf1_param[0][0],    8},
	{OEMTEXT("vf1_p0_p1"),  INITYPE_ARGU32, np2cfg.vf1_param[0][1],    8},
	{OEMTEXT("vf1_p0_p2"),  INITYPE_ARGU32, np2cfg.vf1_param[0][2],    8},
	{OEMTEXT("vf1_p1_fc"),  INITYPE_UINT8,  &np2cfg.vf1_profile[1][0], 3},
	{OEMTEXT("vf1_p1_fno"), INITYPE_UINT8,  &np2cfg.vf1_profile[1][1], 2},
	{OEMTEXT("vf1_p1_p0"),  INITYPE_ARGU32, np2cfg.vf1_param[1][0],    8},
	{OEMTEXT("vf1_p1_p1"),  INITYPE_ARGU32, np2cfg.vf1_param[1][1],    8},
	{OEMTEXT("vf1_p1_p2"),  INITYPE_ARGU32, np2cfg.vf1_param[1][2],    8},
	{OEMTEXT("vf1_p2_fc"),  INITYPE_UINT8,  &np2cfg.vf1_profile[2][0], 3},
	{OEMTEXT("vf1_p2_fno"), INITYPE_UINT8,  &np2cfg.vf1_profile[2][1], 2},
	{OEMTEXT("vf1_p2_p0"),  INITYPE_ARGU32, np2cfg.vf1_param[2][0],    8},
	{OEMTEXT("vf1_p2_p1"),  INITYPE_ARGU32, np2cfg.vf1_param[2][1],    8},
	{OEMTEXT("vf1_p2_p2"),  INITYPE_ARGU32, np2cfg.vf1_param[2][2],    8},
#endif

	// Keyrepeat
	{OEMTEXT("keyrepeat_enable"), INITYPE_BOOL,	&np2cfg.keyrepeat_enable,	0},
	{OEMTEXT("keyrepeat_delay"), INITYPE_UINT16,	&np2cfg.keyrepeat_delay,	500},
	{OEMTEXT("keyrepeat_interval"), INITYPE_UINT16,	&np2cfg.keyrepeat_interval,	50},
};
// clang-format on

#define	INIITEMS	(sizeof(iniitem) / sizeof(INITBL))


static BOOL iniread_flag[INIITEMS];

static int
calc_index(const INITBL *p)
{
	UINT offset;
	UINT idx;

	if (p) {
		offset = (const OEMCHAR *)p - (const OEMCHAR *)iniitem;
		if ((offset % sizeof(iniitem[0])) == 0) {
			idx = offset / sizeof(iniitem[0]);
			if (idx < INIITEMS) {
				return idx;
			}
		}
	}
	return -1;
}

static void
update_iniread_flag(const INITBL *p)
{
	int idx;

	idx = calc_index(p);
	if (idx >= 0) {
		iniread_flag[idx] = TRUE;
	}
}

static BOOL
read_iniread_flag(const INITBL *p)
{
	int idx;

	idx = calc_index(p);
	if (idx >= 0) {
		return iniread_flag[idx];
	}
	return FALSE;
}

void initload(void) {
	OEMCHAR path[MAX_PATH];

#if defined(SUPPORT_BMS)
	/* Bank memory lives outside NP2CFG. Reset it when switching machines. */
	static const _BMSIOCFG bank_defaults = { FALSE, 0xec, 0xffff, 16 };
	bmsiocfg = bank_defaults;
#endif
	np2oscfg.shortcut = 3;
	np2oscfg.thickframe = 1;
	np2oscfg.scrn_mul = 8;
	/* Win32 uses CW_USEDEFAULT for a window with no saved position. */
	np2oscfg.winx = np2oscfg.winy = INT32_MIN;
	np2oscfg.save_position = 1;
	memset(iniread_flag, 0, sizeof(iniread_flag));
	initgetfile(path, NELEMENTS(path));
	fprintf(stderr, OEMTEXT("Loading %s from %s\n"), inifile, path);
//	TRACEOUT(OEMTEXT("Loading %s from %s", inifile, path));
	ini_read(path, ini_title, iniitem, INIITEMS);
#if defined(SUPPORT_VIDEOFILTER)
	/* The core iterates these counts directly over the fixed profile arrays. */
	np2cfg.vf1_pcount = MIN(MAX(np2cfg.vf1_pcount, 1), NELEMENTS(np2cfg.vf1_profile));
	if(np2cfg.vf1_pno >= np2cfg.vf1_pcount) {
		np2cfg.vf1_pno = 0;
	}
	for(unsigned i = 0; i < NELEMENTS(np2cfg.vf1_profile); ++i) {
		uint8_t* profile = np2cfg.vf1_profile[i];
		profile[0] = MIN(profile[0], NELEMENTS(np2cfg.vf1_param[i]));
		if(profile[1] >= profile[0]) {
			profile[1] = 0;
		}
	}
#endif
	np2oscfg.background &= 3;
	if(np2oscfg.wintype > 2) {
		np2oscfg.wintype = 0;
	}
	if(!np2oscfg.scrn_mul) {
		np2oscfg.scrn_mul = 8;
	}
	if (np2oscfg.rotation > 2)
		np2oscfg.rotation = 0;
	if(np2cfg.KEY_MODE > 3) {
		np2cfg.KEY_MODE = 0;
	}
	if(np2oscfg.f12copy > NP2_F12_NONE) {
		np2oscfg.f12copy = NP2_F12_NONE;
	}
	if(np2oscfg.knjpaste > 2) {
		np2oscfg.knjpaste = 0;
	}
	if(np2oscfg.wheelact > 4) {
		np2oscfg.wheelact = 0;
	}
	if(np2oscfg.wheelac2 > 4) {
		np2oscfg.wheelac2 = 0;
	}
	if(np2oscfg.mousemul <= 0) {
		np2oscfg.mousemul = 1;
	}
	if(np2oscfg.mousediv <= 0) {
		np2oscfg.mousediv = 1;
	}
	np2cfg.vol_master = MIN(np2cfg.vol_master, 100);
	np2cfg.MOTORVOL = MIN(np2cfg.MOTORVOL, 100);
	np2cfg.fddSndVol = MIN(np2cfg.fddSndVol, 200);
	np2cfg.boardSndVol = MIN(np2cfg.boardSndVol, 200);
}

void initsave(void) {
#if !defined(NP2_HOST_SHARED)

	OEMCHAR	path[MAX_PATH];

	initgetfile(path, NELEMENTS(path));
	fprintf(stderr, OEMTEXT("Saving %s to %s\n"), inifile, path);
	ini_write(path, ini_title, iniitem, INIITEMS);
#endif
}

int np2_sdl_default_config(const char *directory) {
	int length = SDL_snprintf(modulefile, sizeof(modulefile), "%s%s", directory, inifile);
	if (length < 0 || (size_t)length >= sizeof(modulefile))
		return SDL_SetError("Default configuration path is too long.");
	return 1;
}

void initgetfile(OEMCHAR *path, unsigned int size) {
	file_cpyname(path, modulefile[0] ? modulefile : file_getcd(inifile), size);
}

static void visit_number(NP2HostVisitor visit, const char *key, unsigned value) {
	char text[16];
	SDL_snprintf(text, sizeof(text), "%u", value);
	visit(key, text);
}

static void visit_system_settings(NP2HostVisitor visit)
{
	/* Use the same oscillator selection as pccore_set, before the guest starts. */
	UINT base = np2cfg.baseclock >= (PCBASECLOCK25 + PCBASECLOCK20) / 2 ? PCBASECLOCK25 : PCBASECLOCK20;
	visit_number(visit, "clk_base", base);
	visit_number(visit, "base_clock_20", PCBASECLOCK20);
	visit_number(visit, "base_clock_25", PCBASECLOCK25);
	visit_number(visit, "clk_mult", MIN(MAX(np2cfg.multiple, 1U), CPU_MULTIPLE_MAX));
	visit_number(visit, "multiplier_limit", CPU_MULTIPLE_MAX);
	visit_number(visit, "CPUSPEED", MAX(np2cfg.emuspeed, 1U));
	visit_number(visit, "CPUSTABF", np2oscfg.cpustabf);
	visit("ITF_WORK", np2cfg.ITF_WORK ? str_true : str_false);
	visit("USE_BIOS", np2cfg.usebios ? str_true : str_false);
	visit("BIOSIOEM", np2cfg.biosioemu ? str_true : str_false);
	visit("USERAM_D", np2cfg.useram_d ? str_true : str_false);
#if defined(SUPPORT_BMS)
	char port[5];
	SDL_snprintf(port, sizeof(port), "%04x", (unsigned)bmsiocfg.port);
	visit("Use_BMS_", bmsiocfg.enabled ? str_true : str_false);
	visit("BMS_Port", port);
	visit_number(visit, "BMS_Size", bmsiocfg.numbanks);
#endif
#if defined(SUPPORT_FAST_MEMORYCHECK)
	visit_number(visit, "memckspd", np2cfg.memcheckspeed);
#endif
	visit("FDDRIVE3", (np2cfg.fddequip & 4) ? str_true : str_false);
	visit("FDDRIVE4", (np2cfg.fddequip & 8) ? str_true : str_false);
	visit_number(visit, "DspClock", np2oscfg.DISPCLK & 3);
#if defined(SUPPORT_ASYNC_CPU)
	visit("ASYNCCPU", np2cfg.asynccpu ? str_true : str_false);
	visit_number(visit, "ASYNCLVL", MIN(np2cfg.asynclvl, 100));
#endif
	visit("calendar", np2cfg.calendar ? str_true : str_false);
	char offset[32];
	SDL_snprintf(offset, sizeof(offset), "%lld", (long long)np2cfg.cal_vofs);
	visit("CAL_VOFS", offset);

#if defined(CPUCORE_IA32)
	UINT memory_limit = MEMORY_MAXSIZE;
#else
	UINT memory_limit = 13;
#endif
	if(np2cfg.dipsw[2] & 0x80) {
		memory_limit = 0; /* V30 mode uses conventional memory only. */
	}
	visit_number(visit, "memory_limit", memory_limit);
	visit_number(visit, "ExMemory", MIN(np2cfg.EXTMEM, memory_limit));

	UINT modes = 0;
#if defined(CPUCORE_IA32) && defined(USE_FPU)
	#if defined(SUPPORT_FPU_SOFTFLOAT) || defined(SUPPORT_FPU_SOFTFLOAT3)
	modes |= 1U << FPU_TYPE_SOFTFLOAT;
	#endif
	#if defined(SUPPORT_FPU_DOSBOX)
	modes |= 1U << FPU_TYPE_DOSBOX;
	#endif
	#if defined(SUPPORT_FPU_DOSBOX2)
	modes |= 1U << FPU_TYPE_DOSBOX2;
	#endif
#endif
	visit_number(visit, "fpu_modes", modes);
	visit_number(visit, "FPU_TYPE", np2cfg.fpu_type);
#if defined(SUPPORT_PCI)
	visit("USE98PCI", np2cfg.usepci ? str_true : str_false);
	visit("P_BIOS32", np2cfg.pci_bios32 ? str_true : str_false);
#endif
}

static void visit_coordinate(NP2HostVisitor visit, const char* key, SINT32 value)
{
	char text[16];
	SDL_snprintf(text, sizeof(text), "%d", (int)value);
	visit(key, text);
}

#if defined(SUPPORT_VIDEOFILTER)
static void visit_filters(NP2HostVisitor visit)
{
	char key[20], values[96];
	visit("vf1_enable", np2cfg.vf1_enable ? str_true : str_false);
	visit_number(visit, "vf1_pcount", np2cfg.vf1_pcount);
	visit_number(visit, "vf1_pno", np2cfg.vf1_pno);
	for(unsigned i = 0; i < NELEMENTS(np2cfg.vf1_profile); ++i) {
		SDL_snprintf(key, sizeof(key), "vf1_p%u_fc", i);
		visit_number(visit, key, np2cfg.vf1_profile[i][0]);
		SDL_snprintf(key, sizeof(key), "vf1_p%u_fno", i);
		visit_number(visit, key, np2cfg.vf1_profile[i][1]);
		for(unsigned j = 0; j < NELEMENTS(np2cfg.vf1_param[i]); ++j) {
			const uint32_t* row = np2cfg.vf1_param[i][j];
			SDL_snprintf(key, sizeof(key), "vf1_p%u_p%u", i, j);
			SDL_snprintf(values, sizeof(values), "%u,%u,%u,%u,%u,%u,%u,%u", row[0], row[1], row[2], row[3], row[4], row[5], row[6], row[7]);
			visit(key, values);
		}
	}
}
#endif

static void visit_screen_settings(NP2HostVisitor visit)
{
#if defined(SUPPORT_VIDEOFILTER)
	visit_filters(visit);
#endif
	char waits[sizeof(np2cfg.wait) * 3];
	visit("Fullscreen", np2oscfg.fullscreen ? str_true : str_false);
	visit_number(visit, "Rotation", np2oscfg.rotation);
	visit_number(visit, "backgrnd", np2oscfg.background);
	visit("thickfrm", np2oscfg.thickframe ? str_true : str_false);
	visit("SVSCRMUL", np2oscfg.svscrmul ? str_true : str_false);
	visit_number(visit, "SCRN_MUL", np2oscfg.scrn_mul);
	visit_number(visit, "WinWidth", np2oscfg.winwidth);
	visit_number(visit, "WinHeight", np2oscfg.winheight);
	visit_coordinate(visit, "WindposX", np2oscfg.winx);
	visit_coordinate(visit, "WindposY", np2oscfg.winy);
	visit("SVWINPOS", np2oscfg.save_position ? str_true : str_false);
	visit("Win_Snap", np2oscfg.winsnap ? str_true : str_false);
	visit_number(visit, "windtype", np2oscfg.wintype);
	visit("TopMost", np2oscfg.topmost ? str_true : str_false);
	visit("toolwind", np2oscfg.toolwin ? str_true : str_false);
	visit("keydispl", np2oscfg.keydisp ? str_true : str_false);
	visit("skbdwind", np2oscfg.skbdwin ? str_true : str_false);
#if defined(CPUCORE_IA32) && defined(SUPPORT_MEMDBG32)
	visit("mdbgwind", np2oscfg.mdbgwin ? str_true : str_false);
#endif
	visit_number(visit, "keydmode", np2oscfg.keydmode == 128 ? 128 : 0);
	visit_number(visit, "SkpFrame", np2oscfg.DRAW_SKIP);
	visit("s_NOWAIT", np2oscfg.NOWAIT ? str_true : str_false);
	visit("DispSync", np2cfg.DISPSYNC ? str_true : str_false);
	visit("Real_Pal", np2cfg.RASTER ? str_true : str_false);
	visit_number(visit, "RPal_tim", MIN(np2cfg.realpal, 64));
	visit_number(visit, "LCD_MODE", np2cfg.LCD_MODE & 3);
	visit("skipline", np2cfg.skipline ? str_true : str_false);
	visit_number(visit, "skplight", MIN(np2cfg.skiplight, 255));
	visit("uPD72020", np2cfg.uPD72020 ? str_true : str_false);
	visit_number(visit, "GRCG_EGC", np2cfg.grcg & 3);
	visit("color16b", np2cfg.color16 ? str_true : str_false);
	visit("GDCWOVRG", np2cfg.gdcwovrg ? str_true : str_false);
#if defined(SUPPORT_PEGC)
	visit("USEPEGCP", np2cfg.usepegcplane ? str_true : str_false);
#endif
	iniwrsetarg8(waits, sizeof(waits), np2cfg.wait, NELEMENTS(np2cfg.wait));
	visit("VRAMwait", waits);
#if defined(SUPPORT_WAB)
	visit_number(visit, "WAB_ANSW", np2cfg.wabasw);
#endif
#if defined(SUPPORT_CL_GD5430)
	visit("USE_CLGD", np2cfg.usegd5430 ? str_true : str_false);
	visit_number(visit, "CLGDTYPE", np2cfg.gd5430type);
	visit("CLGDFCUR", np2cfg.gd5430fakecur ? str_true : str_false);
#endif
}

static void visit_audio_settings(NP2HostVisitor visit)
{
	char board[3];
	SDL_snprintf(board, sizeof(board), "%02x", (unsigned)np2cfg.SOUND_SW);
	visit("SNDboard", board);
#if defined(SUPPORT_SOUND_SB16)
	visit("sound_sb16", str_true);
#else
	visit("sound_sb16", str_false);
#endif
#if defined(SUPPORT_PX)
	visit("sound_px", str_true);
#else
	visit("sound_px", str_false);
#endif
	visit_number(visit, "BEEP_vol", np2cfg.BEEP_VOL);
	visit("NBEEPOFS", np2cfg.nbeepofs ? str_true : str_false);
	visit_number(visit, "volume_F", np2cfg.vol_fm);
	visit_number(visit, "volume_S", np2cfg.vol_ssg);
	visit_number(visit, "volume_A", np2cfg.vol_adpcm);
	visit_number(visit, "volume_P", np2cfg.vol_pcm);
	visit_number(visit, "volume_R", np2cfg.vol_rhythm);
	visit_number(visit, "DAVOLUME", np2cfg.davolume);
}

static void visit_input_settings(NP2HostVisitor visit)
{
	visit("keyboard", np2oscfg.KEYBOARD == KEY_KEY101 ? "101" : "106");
	visit_number(visit, "KEY_MODE", np2cfg.KEY_MODE);
	visit("keyrepeat_enable", np2cfg.keyrepeat_enable ? str_true : str_false);
	visit_number(visit, "keyrepeat_delay", np2cfg.keyrepeat_delay);
	visit_number(visit, "keyrepeat_interval", np2cfg.keyrepeat_interval);
	visit_number(visit, "XSHIFT", np2cfg.XSHIFT);
	visit("usenlock", np2oscfg.usenumlock ? str_true : str_false);
	visit("xrollkey", np2oscfg.xrollkey ? str_true : str_false);
	visit_number(visit, "F12_COPY", np2oscfg.f12copy);
	visit("SYSKHOOK", np2oscfg.syskhook ? str_true : str_false);
#if defined(_WIN32)
	visit("RAWMOUSE", np2oscfg.rawmouse ? str_true : str_false);
#endif
	char shortcut[3];
	SDL_snprintf(shortcut, sizeof(shortcut), "%02x", (unsigned)np2oscfg.shortcut);
	visit("shortcut", shortcut);
	visit("DRAGDROP", np2oscfg.dragdrop ? str_true : str_false);
	visit_number(visit, "knjpaste", np2oscfg.knjpaste);
	visit_number(visit, "MOUSEMUL", np2oscfg.mousemul);
	visit_number(visit, "MOUSEDIV", np2oscfg.mousediv);
	visit("MOUSE_NC", np2oscfg.mouse_nc ? str_true : str_false);
	visit("SLOWMOUS", np2cfg.slowmous ? str_true : str_false);
	visit("btn_MODE", np2cfg.BTN_MODE ? str_true : str_false);
	visit("btnRAPID", np2cfg.BTN_RAPID ? str_true : str_false);
	visit("MS_RAPID", np2cfg.MOUSERAPID ? str_true : str_false);
	visit_number(visit, "WHEELACT", np2oscfg.wheelact);
	visit_number(visit, "WHEELAC2", np2oscfg.wheelac2);
}

static void visit_midi_settings(NP2HostVisitor visit)
{
	char switches[3];
	visit("USEMPU98", np2cfg.mpuenable ? str_true : str_false);
	SDL_snprintf(switches, sizeof(switches), "%02x", (unsigned)np2cfg.mpuopt);
	visit("optMPU98", switches);
	visit("optMPUAT", np2cfg.mpu_at ? str_true : str_false);
	visit_number(visit, "mpu98port", np2oscfg.mpu.port);
	visit("mpu98map", np2oscfg.mpu.mout);
	visit("mpu98min", np2oscfg.mpu.min);
	visit("mpu98mdl", np2oscfg.mpu.mdl);
#if defined(SUPPORT_SMPU98)
	visit("USE_SMPU", np2cfg.smpuenable ? str_true : str_false);
	SDL_snprintf(switches, sizeof(switches), "%02x", (unsigned)np2cfg.smpuopt);
	visit("opt_SMPU", switches);
	visit("SMPUMUTB", np2cfg.smpumuteB ? str_true : str_false);
	visit("smpuAmap", np2oscfg.smpuA.mout);
	visit("smpuAmin", np2oscfg.smpuA.min);
	visit("smpuAmdl", np2oscfg.smpuA.mdl);
	visit("smpuBmap", np2oscfg.smpuB.mout);
	visit("smpuBmin", np2oscfg.smpuB.min);
	visit("smpuBmdl", np2oscfg.smpuB.mdl);
#endif
}

static void visit_port_settings(NP2HostVisitor visit)
{
	visit("jast_snd", np2oscfg.jastsnd ? str_true : str_false);
	visit("PRNCAP", np2oscfg.printer ? str_true : str_false);
#if defined(SUPPORT_PC9861K)
	visit("pc9861_e", np2cfg.pc9861enable ? str_true : str_false);
#endif
	for(unsigned i = 0; i < MAX_SERIAL_PORT_NUM; ++i) {
		const COMCFG* cfg = &np2oscfg.com[i];
		char key[16];
		SDL_snprintf(key, sizeof(key), "com%uport", i + 1);
		visit_number(visit, key, cfg->port);
		SDL_snprintf(key, sizeof(key), "com%ummap", i + 1);
		visit(key, cfg->mout);
		SDL_snprintf(key, sizeof(key), "com%udir", i + 1);
		visit(key, cfg->direct ? str_true : str_false);
		SDL_snprintf(key, sizeof(key), "com%u_bps", i + 1);
		visit_number(visit, key, cfg->speed);
	}
}

void np2_sdl_visit_settings(NP2HostVisitor visit) {
	char mapping[32];
	visit("path", modulefile);
	visit("section", ini_title);
	visit_number(visit, "path_capacity", sizeof(modulefile));
	visit("fontfile", np2cfg.fontfile);
	visit("biospath", np2cfg.biospath);
#if defined(SUPPORT_RESUME)
	visit("e_resume", np2oscfg.resume ? str_true : str_false);
#endif
#if defined(SUPPORT_STATSAVE)
	visit("STATSAVE", np2cfg.statsave ? str_true : str_false);
#endif
	visit_number(visit, "device_capacity", sizeof(np2oscfg.sound_device));
	visit_system_settings(visit);
	visit_screen_settings(visit);
	visit_audio_settings(visit);
	visit_input_settings(visit);
	visit_midi_settings(visit);
	visit_port_settings(visit);
#if defined(SUPPORT_HOSTDRV)
	visit("use_hdrv", np2cfg.hdrvenable ? str_true : str_false);
	visit("hdrvroot", np2cfg.hdrvroot);
	visit_number(visit, "hdrv_acc", np2cfg.hdrvacc);
#endif
#if defined(SUPPORT_NET) && defined(SUPPORT_LGY98)
	visit("USELGY98", np2cfg.uselgy98 ? str_true : str_false);
	visit_number(visit, "LGY98_IO", np2cfg.lgy98io);
	visit_number(visit, "LGY98IRQ", np2cfg.lgy98irq);
	iniwrsetarg8(mapping, sizeof(mapping), np2cfg.lgy98mac, sizeof(np2cfg.lgy98mac));
	visit("LGY98MAC", mapping);
	#if defined(_WINDOWS)
	visit("NP2NETTAP", np2cfg.np2nettap);
	#endif
#endif
	visit("sounddrv", snddrv_num2drv(np2oscfg.snddrv));
	visit("snddev_n", np2oscfg.sound_device);
	visit_number(visit, "volume_M", np2cfg.vol_master);
	visit_number(visit, "Seek_Vol", np2cfg.MOTORVOL);
	visit_number(visit, "FDDSndVol", np2cfg.fddSndVol);
	visit_number(visit, "BrdSndVol", np2cfg.boardSndVol);
	visit("Seek_Snd", np2cfg.MOTOR ? str_true : str_false);
#if defined(SUPPORT_IDEIO)
	visit_number(visit, "IDE1TYPE", np2cfg.idetype[0]);
	visit_number(visit, "IDE2TYPE", np2cfg.idetype[1]);
	visit_number(visit, "IDE3TYPE", np2cfg.idetype[2]);
	visit_number(visit, "IDE4TYPE", np2cfg.idetype[3]);
	visit_number(visit, "IDERWAIT", np2cfg.iderwait);
	visit_number(visit, "IDEWWAIT", np2cfg.idewwait);
	visit("IDE_BIOS", np2cfg.idebios ? str_true : str_false);
	visit("AIDEBIOS", np2cfg.autoidebios ? str_true : str_false);
	visit("USECDECC", np2cfg.usecdecc ? str_true : str_false);
	visit("CDDTSKIP", np2cfg.cddtskip ? str_true : str_false);
#endif
	visit("Joystick", np2oscfg.JOYPAD1 ? str_true : str_false);
	visit("Joy1_dev", np2oscfg.JOYDEV[0]);
	iniwrsetarg8(mapping, sizeof(mapping), np2oscfg.JOYAXISMAP[0], JOY_NAXIS);
	visit("Joy1amap", mapping);
	iniwrsetarg8(mapping, sizeof(mapping), np2oscfg.JOYBTNMAP[0], JOY_NBUTTON);
	visit("Joy1bmap", mapping);
	iniwrsetarg8(mapping, sizeof(mapping), np2oscfg.JOY1BTN, JOY_NBUTTON);
	visit("Joy1_btn", mapping);
#if defined(SUPPORT_GAMEPORT)
	visit("GAMEPORT", np2cfg.gameport ? str_true : str_false);
	visit("ANLG_JOY", np2cfg.analogjoy ? str_true : str_false);
#endif
}
