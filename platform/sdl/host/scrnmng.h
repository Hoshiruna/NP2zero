#ifndef NP2_SDL_SCRNMNG_H
#define NP2_SDL_SCRNMNG_H

#include <menu/vramhdl.h>
#include	<video/vram/scrndraw.h>

enum {
	RGB24_B	= 2,
	RGB24_G	= 1,
	RGB24_R	= 0
};

typedef struct {
	UINT8	*ptr;
	int	xalign;
	int	yalign;
	int	width;
	int	height;
	UINT	bpp;
	int	extend;
} SCRNSURF;

enum {
	SCRNMODE_FULLSCREEN	= 0x01,
	SCRNMODE_HIGHCOLOR	= 0x02,
	SCRNMODE_ROTATE		= 0x10,
	SCRNMODE_ROTATEDIR	= 0x20,
	SCRNMODE_ROTATELEFT	= (SCRNMODE_ROTATE + 0),
	SCRNMODE_ROTATERIGHT	= (SCRNMODE_ROTATE + SCRNMODE_ROTATEDIR),
	SCRNMODE_ROTATEMASK	= 0x30,
};

#ifdef __cplusplus
extern "C" {
#endif

void scrnmng_getsize(int* pw, int* ph);
void scrnmng_setwidth(int posx, int width);
#define scrnmng_setextend(e)
void scrnmng_setheight(int posy, int height);
const SCRNSURF *scrnmng_surflock(void);
void scrnmng_surfunlock(const SCRNSURF* surf, const UINT8* dirty);

BOOL scrnmng_isfullscreen(void);
#define	scrnmng_haveextend()	(0)
int scrnmng_getbpp(void);
#define scrnmng_allflash()
#define scrnmng_palchanged()

RGB16 scrnmng_makepal16(RGB32 pal32);

// ---- for SDL

BRESULT scrnmng_create(void *child);
SDL_Window *scrnmng_window(void);
void scrnmng_setmode(UINT8 mode);
BOOL scrnmng_set_window_scale(int eighths);
BOOL scrnmng_failed(void);
void scrnmng_device_lost(void);
void scrnmng_reset_texture(void);
void scrnmng_defer_present(void);
void scrnmng_flush_present(void);
void scrnmng_repaint(void);
BOOL scrnmng_map_point(float x, float y, int *px, int *py);
void scrnmng_destroy(void);


// ---- for menubase

typedef struct {
	int		width;
	int		height;
	int		bpp;
} SCRNMENU;

BRESULT scrnmng_entermenu(SCRNMENU *smenu);
void scrnmng_leavemenu(void);
void scrnmng_menudraw(const RECT_T *rct);
void scrnmng_update(void);
void scrnmng_updatecursor(void);

void scrnmng_updatefsres(void);
void scrnmng_blthdc(void);
void scrnmng_bltwab(void);
BRESULT scrnmng_copy_bmp(UINT8 *dst, int stride);
bool scrnmng_save_bmp(const char* path);
void scrnmng_forget_frames(void);
int scrnmng_copy_bgra(int source, UINT8* data, int capacity, int* width, int* height);

#ifdef __cplusplus
}
#endif

#endif	/* NP2_SDL_SCRNMNG_H */

