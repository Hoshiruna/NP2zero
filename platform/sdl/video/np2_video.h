// SPDX-License-Identifier: MIT
#pragma once

#include <stdbool.h>
#include <SDL3/SDL_video.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct NP2Video NP2Video;

typedef enum { NP2_VIDEO_NORMAL, NP2_VIDEO_LEFT, NP2_VIDEO_RIGHT } NP2Rotation;

/* Main thread only. The caller owns the window and the SDL video subsystem.
 * Read SDL_GetError() on failure. Destroy the renderer before the window. */
NP2Video *np2_video_create(SDL_Window *window);
void np2_video_destroy(NP2Video *video);

/* Recreate the texture on a size change or SDL_EVENT_RENDER_DEVICE_RESET.
 * Frames are top-down RGB565 or XRGB8888, with pitch measured in bytes. */
bool np2_video_configure(NP2Video *video, int width, int height, int bpp);
/* Pass the full frame buffer. A NULL dirty rectangle reuses the texture
 * unless it has been recreated or an upload was skipped while minimized. */
bool np2_video_present(NP2Video* video, const void* pixels, int pitch, NP2Rotation rotation, const SDL_Rect* dirty);
bool np2_video_map_point(NP2Video *video, NP2Rotation rotation, float x, float y, int *px, int *py);

#ifdef __cplusplus
}
#endif
