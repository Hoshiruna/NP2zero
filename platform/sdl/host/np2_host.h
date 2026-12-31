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
enum { NP2_HOST_PLAYBACK = 0, NP2_HOST_JOYSTICK = 1 };
NP2_HOST_API int32_t np2_host_read_settings(const char *config_utf8, NP2HostVisitor visit);
/* Device keys are exact playback names or decimal joystick indices. */
NP2_HOST_API int32_t np2_host_list_devices(int32_t kind, NP2HostVisitor visit);

/* Call on the main thread, one machine at a time. A null configuration
   selects the desktop defaults. An explicit path must name a readable file. */
NP2_HOST_API int32_t np2_host_open(const char *config_utf8);

/* Windows only. The caller owns the child HWND until after close. */
NP2_HOST_API int32_t np2_host_open_embedded(const char *config_utf8, void *child_hwnd);

/* Embedded fullscreen is applied to the outer window by the caller.
   Rotation is 0 (normal), 1 (left), or 2 (right). Frame interval is 0..255. */
NP2_HOST_API int32_t np2_host_set_video_mode(int32_t fullscreen, int32_t rotation);
NP2_HOST_API int32_t np2_host_set_frame_pacing(int32_t no_wait, int32_t interval);
NP2_HOST_API int32_t np2_host_set_mouse_capture(int32_t enabled);
NP2_HOST_API int32_t np2_host_set_menu_active(int32_t open);
enum { NP2_HOST_MENU = 1, NP2_HOST_CAPTURE = 2, NP2_HOST_FULLSCREEN = 4 };
/* Consume desktop shortcuts after stepping, including while paused. */
NP2_HOST_API int32_t np2_host_take_shortcuts(void);

/* Pump native events and execute at most one frame. WAIT means the caller
   can yield before trying again. Close the session after EXIT or a device error. */
NP2_HOST_API int32_t np2_host_step(void);
NP2_HOST_API int32_t np2_host_set_paused(int32_t paused);
NP2_HOST_API int32_t np2_host_reset(void);
NP2_HOST_API void np2_host_close(void);

/* Borrowed UTF-8 text. Copy it before the next call. */
NP2_HOST_API const char *np2_host_error(void);

#ifdef __cplusplus
}
#endif
