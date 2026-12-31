// SPDX-License-Identifier: MIT
#include "np2_video.h"
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_error.h>

struct NP2Video {
	SDL_Window *window;
	SDL_Renderer *renderer;
	SDL_Texture *texture;
	int width;
	int height;
	int bytes_per_pixel;
};

NP2Video *np2_video_create(SDL_Window *window) {
	NP2Video *video = SDL_calloc(1, sizeof(*video));
	if (!video)
		return NULL;
	video->window = window;
	video->renderer = SDL_CreateRenderer(window, NULL);
	if (!video->renderer) {
		SDL_free(video);
		return NULL;
	}
	return video;
}

void np2_video_destroy(NP2Video *video) {
	if (!video)
		return;
	if (video->texture)
		SDL_DestroyTexture(video->texture);
	SDL_DestroyRenderer(video->renderer);
	SDL_free(video);
}

bool np2_video_configure(NP2Video *video, int width, int height, int bpp) {
	if (width <= 0 || height <= 0 || (bpp != 16 && bpp != 32))
		return SDL_SetError("Invalid frame format: %dx%d at %d bpp", width, height, bpp);

	SDL_PixelFormat format = bpp == 16 ? SDL_PIXELFORMAT_RGB565 : SDL_PIXELFORMAT_XRGB8888;
	SDL_Texture *texture =
	    SDL_CreateTexture(video->renderer, format, SDL_TEXTUREACCESS_STREAMING, width, height);
	if (!texture)
		return false;

	if (video->texture)
		SDL_DestroyTexture(video->texture);
	video->texture = texture;
	video->width = width;
	video->height = height;
	video->bytes_per_pixel = bpp / 8;
	return true;
}

/* Keep letterboxing and pointer mapping in the same coordinate system. */
static SDL_FRect viewport(const NP2Video *video, NP2Rotation rotation, int w, int h) {
	float width = (float)(rotation == NP2_VIDEO_NORMAL ? video->width : video->height);
	float height = (float)(rotation == NP2_VIDEO_NORMAL ? video->height : video->width);
	float scale = SDL_min(w / width, h / height);
	width *= scale;
	height *= scale;
	SDL_FRect area = {(w - width) * 0.5f, (h - height) * 0.5f, width, height};
	return area;
}

bool np2_video_present(NP2Video *video, const void *pixels, int pitch, NP2Rotation rotation) {
	if (!video->texture || !pixels || pitch / video->bytes_per_pixel < video->width)
		return SDL_SetError("Invalid video frame or pitch");

	int w, h;
	if (!SDL_GetRenderOutputSize(video->renderer, &w, &h))
		return false;
	if (w <= 0 || h <= 0)
		return true;

	if (!SDL_UpdateTexture(video->texture, NULL, pixels, pitch) ||
	    !SDL_RenderClear(video->renderer))
		return false;

	SDL_FRect area = viewport(video, rotation, w, h);
	if (rotation == NP2_VIDEO_NORMAL) {
		if (!SDL_RenderTexture(video->renderer, video->texture, NULL, &area))
			return false;
	} else {
		/* Swap the destination axes about the output center before the quarter turn. */
		SDL_FRect dst = {(w - area.h) * 0.5f, (h - area.w) * 0.5f, area.h, area.w};
		double degrees = rotation == NP2_VIDEO_LEFT ? -90.0 : 90.0;
		if (!SDL_RenderTextureRotated(video->renderer, video->texture, NULL, &dst, degrees, NULL,
		                              SDL_FLIP_NONE))
			return false;
	}
	return SDL_RenderPresent(video->renderer);
}

bool np2_video_map_point(NP2Video *video, NP2Rotation rotation, float x, float y, int *px,
                         int *py) {
	/* Mouse coordinates use window units even on high-density displays. */
	int w, h;
	if (!video->texture || !SDL_GetWindowSize(video->window, &w, &h) || x < 0 || y < 0 || x >= w ||
	    y >= h)
		return false;

	SDL_FRect area = viewport(video, rotation, w, h);
	x -= area.x;
	y -= area.y;
	if (x < 0 || y < 0 || x >= area.w || y >= area.h)
		return false;
	if (rotation == NP2_VIDEO_NORMAL) {
		*px = (int)((double)x * video->width / area.w);
		*py = (int)((double)y * video->height / area.h);
	} else {
		int u = (int)((double)x * video->height / area.w);
		int v = (int)((double)y * video->width / area.h);
		*px = rotation == NP2_VIDEO_LEFT ? video->width - 1 - v : v;
		*py = rotation == NP2_VIDEO_LEFT ? u : video->height - 1 - u;
	}
	return true;
}
