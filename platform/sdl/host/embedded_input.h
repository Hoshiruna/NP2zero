// SPDX-License-Identifier: MIT
#pragma once

void embedded_input_init(HWND child);
void embedded_input_update(BOOL shortcuts, BOOL raw);
BOOL embedded_input_raw(void);
BOOL embedded_input_lost_focus(void);
void embedded_input_deinit(void);
