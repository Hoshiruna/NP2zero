#pragma once

#include "np2_host.h"

int np2_sdl_default_config(const char *directory);
int np2_sdl_load_config(const char *config, char *base_dir);
void np2_sdl_visit_settings(NP2HostVisitor visit);
int np2_sdl_configure(const char *config, int argc, char **argv);
int32_t np2_sdl_start(const char *config, int argc, char **argv);
void np2_sdl_report_error(const char *device, const char *reason);
void np2_sdl_reset_pacing(void);
int32_t np2_sdl_advance(void);
