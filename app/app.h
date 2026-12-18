/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* FizzBang's settings for fm1-base, and the app's half of the platform contract (base/include/plat.h). */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "FIZZBANG"
#define APP_SPLASH_RGB RGB(40, 200, 170)
#define APP_BLOCK 256u                   /* frames per audio block: 5.8 ms at 44,117.6 Hz */
#define APP_TOUCH                        /* velocity from the keys (fm1-base lib/touch.h) */
#define APP_CANVAS_PX (240u * 48u)       /* the screen drawn in strips 48 rows high: 23 KB of pool, not 69 KB */

/* the store: only the panel calibration so far (the platform's own); FizzBang's objects come in Phase 2 */
enum { OBJ_PANEL, OBJ_NOBJ };
#define APP_STORE_MAP {0xDC000u}

/* the contract: the platform calls these */
void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

/* the host simulator's checks (host/plat_host.c "expect") */
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
