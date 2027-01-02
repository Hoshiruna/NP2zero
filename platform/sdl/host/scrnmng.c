#include <compiler.h>
#include "inputmng.h"
#include "host_internal.h"
#include "scrnmng.h"
#include <menu/base/menubase.h>
#include <pccore.h>
#include "np2.h"
#include "taskmng.h"
#include <video/np2_video.h>
#if defined(SUPPORT_WAB)
#include <video/wab/wab.h>
#endif

static SDL_Window *window;
static NP2Video *video;
static VRAMHDL frame;
static int frame_source = -1;
static VRAMHDL saved_frames[2];
static VRAMHDL menu_frame;
static BOOL defer_present;
static SDL_Rect pending_upload;
static SCRNSURF surface;
static NP2Rotation rotation;
static int window_scale = 8;
static BOOL video_initialized;
static BOOL embedded;
static BOOL failed;

static const char app_name[] =
#if defined(CPUCORE_IA32)
    "Neko Project II kai + IA-32"
#else
    "Neko Project II kai"
#endif
;

static void report_error(const char *reason) {
	char message[1024];
	SDL_strlcpy(message, reason, sizeof(message));
	np2_sdl_report_error("SDL3 video", message);
}

static void video_error(const char *reason) {
	if (failed)
		return;
	failed = TRUE;
	report_error(reason);
	taskmng_exit();
}

static BOOL set_window_size(int width, int height, NP2Rotation orientation) {
	if (embedded)
		return TRUE;
	int w = (orientation == NP2_VIDEO_NORMAL ? width : height) * window_scale / 8;
	int h = (orientation == NP2_VIDEO_NORMAL ? height : width) * window_scale / 8;
#if defined(NP2_HOST_SHARED)
	SDL_Rect area;
	if(SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(window), &area)) {
		int top, left, bottom, right;
		if(SDL_GetWindowBordersSize(window, &top, &left, &bottom, &right)) {
			area.w -= left + right;
			area.h -= top + bottom;
		}
		double fit = SDL_min((double)area.w / SDL_max(w, 1), (double)area.h / SDL_max(h, 1));
		if(fit > 0 && fit < 1) {
			w = (int)(w * fit);
			h = (int)(h * fit);
		}
	}
#endif
	return SDL_SetWindowSize(window, SDL_max(w, 1), SDL_max(h, 1));
}

BOOL scrnmng_set_window_scale(int eighths)
{
	int previous = window_scale;
	window_scale = eighths;
	if(!scrnmng_isfullscreen() && !set_window_size(surface.width, surface.height, rotation)) {
		window_scale = previous;
		return FALSE;
	}
	return TRUE;
}

void scrnmng_forget_frames(void)
{
	frame_source = -1;
	VRAM_RELEASE(saved_frames[NP2_SCREEN_PC98]);
	VRAM_RELEASE(saved_frames[NP2_SCREEN_WAB]);
}

/* Keep the last frame of each output when a mode change replaces the display buffer. */
static void retire_frame(void)
{
	SDL_zero(pending_upload);
#if defined(NP2_HOST_SHARED)
	if(frame_source >= 0) {
		saved_frames[frame_source] = frame;
		frame = NULL;
	}
#endif
	frame_source = -1;
	VRAM_RELEASE(frame);
}

/* Both outputs can use the same resolution. Restore the PC-98 buffer before
	drawing dirty lines so unchanged rows never come from the WAB. */
static void begin_frame(int source)
{
#if defined(NP2_HOST_SHARED)
	if(frame_source == source) {
		return;
	}
	VRAMHDL next = saved_frames[source];
	saved_frames[source] = NULL;
	if(next && (next->width != frame->width || next->height != frame->height || next->bpp != frame->bpp)) {
		VRAM_RELEASE(next);
	}
	if(!next && frame_source >= 0) {
		next = vram_create(frame->width, frame->height, FALSE, frame->bpp);
		if(!next) {
			/* Keep displaying video even if we cannot retain the other output. */
			ZeroMemory(frame->ptr, frame->yalign * frame->height);
		}
	}
	if(next) {
		retire_frame();
		frame = next;
		surface.ptr = frame->ptr;
	}
#else
	(void)source;
#endif
}

static BRESULT resize_frame(int width, int height) {
	if (failed || !video)
		return FAILURE;
	if (frame && frame->width == width && frame->height == height)
		return SUCCESS;
	if (menuvram)
		menubase_close();

	int bpp = draw32bit ? 32 : 16;
	VRAMHDL next = vram_create(width, height, FALSE, bpp);
	if (!next) {
		video_error("Cannot allocate the video frame.");
		return FAILURE;
	}
	if (!np2_video_configure(video, width, height, bpp) ||
	    (frame && !scrnmng_isfullscreen() && !set_window_size(width, height, rotation))) {
		video_error(SDL_GetError());
		vram_destroy(next);
		return FAILURE;
	}
	retire_frame();
	frame = next;
	surface.ptr = frame->ptr;
	surface.width = frame->width;
	surface.height = frame->height;
	surface.xalign = frame->xalign;
	surface.yalign = frame->yalign;
	surface.bpp = frame->bpp;
	return SUCCESS;
}

static SDL_Window *create_window(void *child) {
#if defined(_WIN32)
	if (child) {
		SDL_PropertiesID properties = SDL_CreateProperties();
		if (!properties)
			return NULL;
		SDL_Window *wrapped = NULL;
		if (SDL_SetPointerProperty(properties, SDL_PROP_WINDOW_CREATE_WIN32_HWND_POINTER, child))
			wrapped = SDL_CreateWindowWithProperties(properties);
		SDL_DestroyProperties(properties);
		return wrapped;
	}
#endif
	return SDL_CreateWindow(app_name, 640, 400, 0);
}

BRESULT scrnmng_create(void *child) {
	window_scale = 8;
	embedded = child != NULL;
#if defined(_WIN32)
	/* Avalonia owns the Win32 message pump. SDL still receives window events. */
	if (embedded)
		SDL_SetHint(SDL_HINT_WINDOWS_ENABLE_MESSAGELOOP, "0");
#endif
	failed = FALSE;
	scrnmode = 0;
	rotation = NP2_VIDEO_NORMAL;
	video_initialized = SDL_InitSubSystem(SDL_INIT_VIDEO);
	if (video_initialized) {
		if(embedded) {
			/* Let the Avalonia parent receive file drops over the child HWND. */
			SDL_SetEventEnabled(SDL_EVENT_DROP_FILE, false);
			SDL_SetEventEnabled(SDL_EVENT_DROP_TEXT, false);
		}
		window = create_window(child);
		if (window)
			video = np2_video_create(window);
	}
	if (!video) {
		video_error(SDL_GetError());
		return FAILURE;
	}
	return resize_frame(640, 400);
}

void scrnmng_destroy(void) {
	if (menuvram)
		menubase_close();
	VRAM_RELEASE(menu_frame);
	scrnmng_forget_frames();
	VRAM_RELEASE(frame);
	ZeroMemory(&surface, sizeof(surface));
	np2_video_destroy(video);
	video = NULL;
	if (window)
		SDL_DestroyWindow(window);
	window = NULL;
	if (video_initialized)
		SDL_QuitSubSystem(SDL_INIT_VIDEO);
	video_initialized = FALSE;
#if defined(_WIN32)
	if (embedded)
		SDL_ResetHint(SDL_HINT_WINDOWS_ENABLE_MESSAGELOOP);
#endif
	embedded = FALSE;
}

SDL_Window *scrnmng_window(void) { return window; }

BOOL scrnmng_isfullscreen(void) { return (scrnmode & SCRNMODE_FULLSCREEN) != 0; }

int scrnmng_getbpp(void) { return frame ? frame->bpp : 16; }

void scrnmng_setmode(UINT8 mode) {
	if (failed || !video || mode == scrnmode)
		return;
	if (menuvram)
		menubase_close();

	NP2Rotation next = NP2_VIDEO_NORMAL;
	switch (mode & SCRNMODE_ROTATEMASK) {
	case SCRNMODE_ROTATELEFT:
		next = NP2_VIDEO_LEFT;
		break;
	case SCRNMODE_ROTATERIGHT:
		next = NP2_VIDEO_RIGHT;
		break;
	}
	bool fullscreen = (mode & SCRNMODE_FULLSCREEN) != 0;
	if (!embedded && fullscreen != scrnmng_isfullscreen() &&
	    !SDL_SetWindowFullscreen(window, fullscreen)) {
		report_error(SDL_GetError());
		return;
	}
	rotation = next;
	scrnmode = mode;
	if (!fullscreen && !set_window_size(frame->width, frame->height, rotation)) {
		video_error(SDL_GetError());
		return;
	}
	np2oscfg.fullscreen = fullscreen;
	np2oscfg.rotation = (UINT8)rotation;
	scrnmng_repaint();
}

void scrnmng_getsize(int *width, int *height) {
	*width = surface.width;
	*height = surface.height;
}

void scrnmng_setwidth(int posx, int width) {
	(void)posx;
	resize_frame(width, surface.height);
}

void scrnmng_setheight(int posy, int height) {
	(void)posy;
	resize_frame(surface.width, height);
}

RGB16 scrnmng_makepal16(RGB32 pal32) {
	RGB16	ret;

	ret = (pal32.p.r & 0xf8) << 8;
#if defined(NP2_SIZE_QVGA)
	ret += (pal32.p.g & 0xfc) << (3 + 16);
#else
	ret += (pal32.p.g & 0xfc) << 3;
#endif
	ret += pal32.p.b >> 3;
	return(ret);
}

const SCRNSURF* scrnmng_surflock(void)
{
	if(!frame || failed) {
		return NULL;
	}
	begin_frame(NP2_SCREEN_PC98);
	return &surface;
}

static void present(const SDL_Rect* dirty)
{
	/* Keep only coordinates. A mode change can replace the buffer mid-frame. */
	if(defer_present && dirty) {
		if(pending_upload.w) {
			SDL_Rect combined;
			if(!SDL_GetRectUnion(&pending_upload, dirty, &combined)) {
				video_error(SDL_GetError());
				return;
			}
			pending_upload = combined;
		} else {
			pending_upload = *dirty;
		}
		return;
	}
	VRAMHDL image = menu_frame ? menu_frame : frame;
	if(!np2_video_present(video, image->ptr, image->yalign, rotation, dirty)) {
		video_error(SDL_GetError());
	}
}

void scrnmng_defer_present(void)
{
	defer_present = TRUE;
}

void scrnmng_flush_present(void)
{
	defer_present = FALSE;
	if(pending_upload.w && !failed && taskmng_isavail()) {
		present(&pending_upload);
	}
	SDL_zero(pending_upload);
}

void scrnmng_repaint(void)
{
	if(!failed && frame) {
		present(NULL);
	}
}

void scrnmng_surfunlock(const SCRNSURF* surf, const UINT8* dirty)
{
	BOOL switched = frame_source != NP2_SCREEN_PC98;
	frame_source = NP2_SCREEN_PC98;
	if(switched || !dirty || surf->height > SURFACE_HEIGHT || menuvram) {
		scrnmng_update();
		return;
	}

	/* Cover all changed rows with one upload, even for disjoint updates. */
	int first = 0;
	int end = surf->height;
	while(first < end && !dirty[first]) {
		++first;
	}
	if(first == end) {
		return;
	}
	while(!dirty[end - 1]) {
		--end;
	}
	SDL_Rect area = { 0, first, surf->width, end - first };
	present(&area);
}

BRESULT scrnmng_entermenu(SCRNMENU *smenu) {
	if (!smenu || failed || !frame)
		return FAILURE;
	smenu->width = frame->width;
	smenu->height = frame->height;
	smenu->bpp = frame->bpp;
	inputmng_set_menu(TRUE);
	return SUCCESS;
}

void scrnmng_leavemenu(void) {
	VRAM_RELEASE(menu_frame);
	inputmng_set_menu(FALSE);
	scrnmng_update();
}

void scrnmng_updatecursor(void) {}

BOOL scrnmng_map_point(float x, float y, int *px, int *py) {
	return video && !failed && np2_video_map_point(video, rotation, x, y, px, py);
}

void scrnmng_menudraw(const RECT_T *rect) {
	RECT_T area;
	if (failed || !menuvram || vram_cliprect(&area, menuvram, rect) != SUCCESS)
		return;
	if (!menu_frame) {
		menu_frame = vram_dupe(frame);
		if (!menu_frame) {
			video_error("Cannot allocate the menu frame.");
			return;
		}
	}

	/* Bit 1 selects a menu pixel. Bit 0 alone restores the emulated image. */
	for (int y = area.top; y < area.bottom; ++y) {
		UINT8 *alpha = menuvram->alpha + y * menuvram->width;
		UINT8 *dst = menu_frame->ptr + y * menu_frame->yalign;
		const UINT8 *base = frame->ptr + y * frame->yalign;
		const UINT8 *menu = menuvram->ptr + y * menuvram->yalign;
		for (int x = area.left; x < area.right; ++x) {
			int offset = x * frame->xalign;
			const UINT8 *src = (alpha[x] & 2) ? menu : base;
			if (alpha[x] == 1)
				alpha[x] = 0;
			memcpy(dst + offset, src + offset, frame->xalign);
		}
	}
	SDL_Rect dirty = { area.left, area.top, area.right - area.left, area.bottom - area.top };
	present(&dirty);
}

void scrnmng_update(void) {
	if (failed || !frame)
		return;
	if(menuvram) {
		scrnmng_menudraw(NULL);
	} else {
		SDL_Rect full = { 0, 0, frame->width, frame->height };
		present(&full);
	}
}

BOOL scrnmng_failed(void) { return failed; }

void scrnmng_device_lost(void) { video_error("The video device is no longer available."); }

void scrnmng_reset_texture(void) {
	if (failed || !frame)
		return;
	if (!np2_video_configure(video, frame->width, frame->height, frame->bpp)) {
		video_error(SDL_GetError());
		return;
	}
	scrnmng_update();
}

void scrnmng_updatefsres(void) {}
void scrnmng_blthdc(void) {}

void scrnmng_bltwab(void) {
#if defined(SUPPORT_WAB)
	if (!np2wabwnd.pixels || resize_frame(np2wab.realWidth, np2wab.realHeight) != SUCCESS)
		return;

	SDL_PixelFormat format;
	switch (np2wabwnd.bpp) {
	case 8:
		begin_frame(NP2_SCREEN_WAB);
		for (int y = 0; y < frame->height; ++y) {
			const UINT8 *src = np2wabwnd.pixels + y * np2wabwnd.pitch;
			UINT8 *dst = frame->ptr + y * frame->yalign;
			for (int x = 0; x < frame->width; ++x) {
				RGB32 color;
				color.d = np2wabwnd.palette[src[x]];
				if (frame->bpp == 32)
					((UINT32 *)dst)[x] = color.d;
				else
					((UINT16 *)dst)[x] = scrnmng_makepal16(color);
			}
		}
		frame_source = NP2_SCREEN_WAB;
		return;
	case 15:
		format = SDL_PIXELFORMAT_XRGB1555;
		break;
	case 16:
		format = SDL_PIXELFORMAT_RGB565;
		break;
	case 24:
		format = SDL_PIXELFORMAT_BGR24;
		break;
	case 32:
		format = SDL_PIXELFORMAT_XRGB8888;
		break;
	default:
		return;
	}
	begin_frame(NP2_SCREEN_WAB);
	if(!SDL_ConvertPixels(frame->width, frame->height, format, np2wabwnd.pixels, np2wabwnd.pitch, frame->bpp == 16 ? SDL_PIXELFORMAT_RGB565 : SDL_PIXELFORMAT_XRGB8888, frame->ptr, frame->yalign)) {
		video_error(SDL_GetError());
		return;
	}
	frame_source = NP2_SCREEN_WAB;
#endif
}

int scrnmng_copy_bgra(int source, UINT8* data, int capacity, int* width, int* height)
{
	if(source != NP2_SCREEN_PC98 && source != NP2_SCREEN_WAB) {
		SDL_SetError("Unknown screen source.");
		return -1;
	}
	VRAMHDL image = source == frame_source ? frame : saved_frames[source];
	if(failed || !image) {
		SDL_SetError("No %s frame is available yet.", source == NP2_SCREEN_WAB ? "WAB" : "PC-98");
		return -1;
	}
	if(image->width <= 0 || image->width > 4096 || image->height <= 0 || image->height > 4096) {
		SDL_SetError("Unsupported screen dimensions.");
		return -1;
	}
	int stride = image->width * 4;
	int bytes = stride * image->height;
	if(data) {
		if(capacity < bytes) {
			SDL_SetError("The screen buffer is too small.");
			return -1;
		}
		SDL_PixelFormat format = image->bpp == 16 ? SDL_PIXELFORMAT_RGB565 : SDL_PIXELFORMAT_XRGB8888;
		if(!SDL_ConvertPixels(image->width, image->height, format, image->ptr, image->yalign, SDL_PIXELFORMAT_BGRA32, data, stride)) {
			return -1;
		}
	}
	*width = image->width;
	*height = image->height;
	return bytes;
}

bool scrnmng_save_bmp(const char* path)
{
	if(!frame || failed) {
		return SDL_SetError("No video frame is available.");
	}
	SDL_PixelFormat format = frame->bpp == 16 ? SDL_PIXELFORMAT_RGB565 : SDL_PIXELFORMAT_XRGB8888;
	SDL_Surface* image = SDL_CreateSurfaceFrom(frame->width, frame->height, format, frame->ptr, frame->yalign);
	if(!image) {
		return false;
	}
	SDL_IOStream* output = SDL_IOFromFile(path, "wb");
	bool saved = output && SDL_SaveBMP_IO(image, output, false) && SDL_FlushIO(output);
	if(output && !SDL_CloseIO(output)) {
		saved = false;
	}
	SDL_DestroySurface(image);
	return saved;
}

/* BMP rows run bottom to top. Exclude the menu and window transforms. */
BRESULT scrnmng_copy_bmp(UINT8 *dst, int stride) {
	if (!frame || !dst || stride < frame->width * 3)
		return FAILURE;
	SDL_PixelFormat format = frame->bpp == 16 ? SDL_PIXELFORMAT_RGB565 : SDL_PIXELFORMAT_XRGB8888;
	for (int y = frame->height - 1; y >= 0; --y) {
		if (!SDL_ConvertPixels(frame->width, 1, format, frame->ptr + y * frame->yalign,
		                       frame->yalign, SDL_PIXELFORMAT_BGR24, dst, stride))
			return FAILURE;
		dst += stride;
	}
	return SUCCESS;
}
