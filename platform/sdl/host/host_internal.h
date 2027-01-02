#pragma once

#include "np2_host.h"

int np2_sdl_default_config(const char *directory);
int np2_sdl_load_config(const char *config, char *base_dir);
void np2_sdl_visit_settings(NP2HostVisitor visit);
void np2_sdl_list_midi_outputs(NP2HostVisitor visit);
void np2_sdl_list_midi_inputs(NP2HostVisitor visit);
int np2_sdl_configure(const char *config, int argc, char **argv);
int32_t np2_sdl_start(const char *config, int argc, char **argv);
void np2_sdl_report_error(const char *device, const char *reason);
void np2_sdl_reset_pacing(void);
int32_t np2_sdl_advance(void);
#if defined(NP2_HOST_SHARED)
void np2_sdl_panels_init(void);
void np2_sdl_panels_quit(void);
void np2_sdl_release_key(void);
int32_t np2_sdl_soft_key(int32_t x, int32_t y);
int32_t np2_sdl_draw_panel(int32_t kind, uint8_t* pixels, int32_t capacity, int32_t* width, int32_t* height, int paused);
uint32_t np2_sdl_take_activity(void);
#endif
