/**
 * @file	wab.c
 * @brief	Window Accelerator Board Interface
 *
 * @author	$Author: SimK $
 */

#include <compiler.h>

#if defined(SUPPORT_WAB)

	#include "np2.h"
	#include <dosio.h>
	#include <cpucore.h>
	#include <pccore.h>
	#include <devices/io/iocore.h>
	#include <joymng.h>
	#include <mousemng.h>
	#include <scrnmng.h>
	#include <soundmng.h>
	#include <sysmng.h>
	#include <common/profile.h>
	#include "ini.h"
	#include <video/vram/dispsync.h>
	#include <video/wab/wab.h>
	#include <common/bmpdata.h>
	#include <video/wab/wabbmpsave.h>
	#if defined(SUPPORT_CL_GD5430)
		#include "cirrus_vga_extern.h"
	#endif
	#include <video/wab/wab_rly.h>

NP2WAB		np2wab = {0};
NP2WABWND	np2wabwnd = {0};
NP2WABCFG	np2wabcfg;

static const OEMCHAR wab_section[] = OEMTEXT("NP2 Window Accelerator");

static int ga_lastwabwidth = 640;
static int ga_lastwabheight = 480;
static int ga_lastrealwidth;
static int ga_lastrealheight;

/**
 * 設定
 */
static const INITBL s_wabwndini[] =
{
	{OEMTEXT("WindposX"),  INITYPE_SINT32,	&np2wabcfg.posx,	0},
	{OEMTEXT("WindposY"),  INITYPE_SINT32,	&np2wabcfg.posy,	0},
	{OEMTEXT("MULTIWND"),  INITYPE_BOOL,	&np2wabcfg.multiwindow,	0},
	{OEMTEXT("MULTHREAD"), INITYPE_BOOL,	&np2wabcfg.multithread,	0},
	{OEMTEXT("HALFTONE"),  INITYPE_BOOL,	&np2wabcfg.halftone,	0},
};

/**
 * 設定読み込み
 */
void wabwin_readini(void)
{
	OEMCHAR szPath[MAX_PATH];

	memset(&np2wabcfg, 0, sizeof(np2wabcfg));
	np2wabcfg.posx = 0;
	np2wabcfg.posy = 0;
	np2wabcfg.multithread = 1;
	np2wabcfg.multiwindow = 0;
	np2wabcfg.halftone = 0;

	milstr_ncpy(szPath, modulefile, sizeof(szPath));
	ini_read(szPath, wab_section, s_wabwndini, NELEMENTS(s_wabwndini));
}

/**
 * 設定書き込み
 */
void wabwin_writeini(void)
{
	if(!np2wabcfg.readonly){
		OEMCHAR szPath[MAX_PATH];
		milstr_ncpy(szPath, modulefile, sizeof(szPath));
		ini_write(szPath, wab_section, s_wabwndini, NELEMENTS(s_wabwndini));
	}
}

void np2wab_setScreenSize(int width, int height)
{
	if(width < 32 || height < 32) {
		width = WAB_RESERVED_WIDTH;
		height = WAB_RESERVED_HEIGHT;
	}
	np2wab.wndWidth = ga_lastwabwidth = width;
	np2wab.wndHeight = ga_lastwabheight = height;
	np2wab.paletteChanged = 1;
}

void np2wab_drawframe(void)
{
	if(!np2wabwnd.ready || !np2wabwnd.drawframe || !np2wabwnd.drawframe()) {
		return;
	}
	// SDL consumes the borrowed VRAM before the next emulation step.
	if(ga_lastrealwidth != np2wab.realWidth || ga_lastrealheight != np2wab.realHeight) {
		ga_lastrealwidth = np2wab.realWidth;
		ga_lastrealheight = np2wab.realHeight;
		np2wab_setScreenSize(ga_lastrealwidth, ga_lastrealheight);
	}
	scrnmng_bltwab();
	scrnmng_update();
}

static void IOOUTCALL np2wab_ofac(UINT port, REG8 dat) {
	TRACEOUT(("WAB: out FACh set relay %04X d=%02X", port, dat));
	dat = dat & ~0xfc;
	if(np2wab.relaystateext != dat){
		np2wab.relaystateext = dat & 0x3;
		np2wab_setRelayState(np2wab.relaystateint|np2wab.relaystateext); // リレーはORで･･･（暫定やっつけ修正）
	}
	(void)port;
	(void)dat;
}
static REG8 IOINPCALL np2wab_ifac(UINT port) {
	//TRACEOUT(("WAB: inp FACh get relay %04X", port));
	return 0xfc | np2wab.relaystateext;
}

// NP2起動時の処理
void np2wab_init(void)
{
	np2wabwnd.pixels = NULL;
	np2wabwnd.ready = 0;
}

void np2wab_reset(const NP2CFG* pConfig)
{
	(void)pConfig;
	np2wabwnd.pixels = NULL;
	np2wabwnd.ready = 0;
	ga_lastrealwidth = 0;
	ga_lastrealheight = 0;
	np2wab.lastWidth = 0;
	np2wab.lastHeight = 0;
	np2wab.realWidth = 0;
	np2wab.realHeight = 0;
	np2wab.relaystateint = 0;
	np2wab.relaystateext = 0;
	np2wab_setRelayState(np2wab.relaystateint|np2wab.relaystateext);

	// 設定値更新とか
	np2wab.wndWidth = WAB_RESERVED_WIDTH;
	np2wab.wndHeight = WAB_RESERVED_HEIGHT;
	np2wab.fps = 60;
	ga_lastwabwidth = 0;
	ga_lastwabheight = 0;

	// パレットを更新させる
	np2wab.paletteChanged = 1;
}

void np2wab_bind(void)
{
	iocore_attachout(0xfac, np2wab_ofac);
	iocore_attachinp(0xfac, np2wab_ifac);
	np2wab.paletteChanged = 1;
	np2wabwnd.ready = 1;
}

// NP2終了時の処理
void np2wab_shutdown(void)
{
	np2wabwnd.ready = 0;
	np2wabwnd.pixels = NULL;
}

void np2wab_setRelayState(REG8 state)
{
	// The internal and external relays share the accelerator display.
	state &= 0x3;
	if((np2wab.relay & 0x3) == state) {
		return;
	}
	np2wab.relay = state;
	if(!np2cfg.wabasw) {
		wabrly_switch();
	}
	if(state) {
		np2wab_setScreenSize(ga_lastwabwidth, ga_lastwabheight);
	} else {
		np2wab.lastWidth = 0;
		np2wab.lastHeight = 0;
		scrnmng_setwidth(dsync.scrnxpos, dsync.scrnxmax);
		scrnmng_setheight(0, dsync.scrnymax);
	}
}

BRESULT np2wab_getbmp(BMPFILE *lpbf, BMPINFO *lpbi, UINT8 **lplppal, UINT8 **lplppixels) {

	BMPDATA		bd;
	BMPFILE		bf;
	UINT		pos;
	BMPINFO		bi;
	UINT align;
	UINT8 *dstpix;

	// 24bit固定
	scrnmng_getsize(&bd.width, &bd.height);
	if (bd.width <= 0 || bd.height <= 0 || bd.width > WAB_MAX_WIDTH || bd.height > WAB_MAX_HEIGHT)
		return FAILURE;
	bd.bpp = 24;

	// Bitmap File
	ZeroMemory(&bf, sizeof(bf));
	bf.bfType[0] = 'B';
	bf.bfType[1] = 'M';
	pos = sizeof(BMPFILE) + sizeof(BMPINFO);
	STOREINTELDWORD(bf.bfOffBits, pos);

	// Bitmap Info
	bmpdata_setinfo(&bi, &bd);
	STOREINTELDWORD(bi.biClrImportant, 0);
	align = bmpdata_getalign(&bi);
	CopyMemory(lpbi, &bi, sizeof(bi));
	*lplppal = NULL;

	// Bitmap File (size)
	STOREINTELDWORD(bf.bfSize, (sizeof(BMPFILE) + sizeof(BMPINFO) + 0 + bmpdata_getalign(&bi) * bd.height));
	CopyMemory(lpbf, &bf, sizeof(bf));

	*lplppixels = (UINT8 *)calloc(bd.height, align);
	if (!*lplppixels) {
		return FAILURE;
	}
	dstpix = *lplppixels;

	// Copy Pixels
	if (scrnmng_copy_bmp(dstpix, align) != SUCCESS) {
		free(*lplppixels);
		return FAILURE;
	}

	return(SUCCESS);
}

/**
 * ウィンドウアクセラレータ画面をBMPで保存
 */
BRESULT np2wab_writebmp(const OEMCHAR *filename) {
	FILEH		fh;
	BMPFILE     bf;
	BMPINFO     bi;
	UINT8       *lppal;
	UINT8       *lppixels;
	int	        pixelssize;

	if (np2wab_getbmp(&bf, &bi, &lppal, &lppixels) != SUCCESS)
		return FAILURE;
	fh = file_create(filename);
	if (fh == FILEH_INVALID)
		goto sswb_err3;

	// Bitmap File
	if (file_write(fh, &bf, sizeof(bf)) != sizeof(bf)) {
		goto sswb_err3;
	}

	// Bitmap Info (パレット不要)
	if (file_write(fh, &bi, sizeof(bi)) != sizeof(bi)) {
		goto sswb_err3;
	}

	// Pixels
	pixelssize = bmpdata_getalign(&bi) * LOADINTELDWORD(bi.biHeight);
	if (file_write(fh, lppixels, pixelssize) != pixelssize) {
		goto sswb_err3;
	}

	free(lppixels);

	file_close(fh);

	return(SUCCESS);

sswb_err3:
	free(lppixels);

	if (fh != FILEH_INVALID)
		file_close(fh);
	return(FAILURE);
}

#endif	/* SUPPORT_WAB */
