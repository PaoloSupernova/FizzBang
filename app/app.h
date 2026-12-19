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

/* the store (docs/RAM_FLASH_BUDGET.md, docs/FORMAT.md): the panel calibration (the platform's own), FizzBang's settings,
 * and three project slots, each a project object and its 16 pattern objects. The slots share fm1-base's pool: 69
 * sectors from 0x97000, one copy of one object a sector, so a save keeps each object's previous copy. The numbers are
 * written in each object's record: keep them from one release to the next */
#define FZB_SLOTS 3u
#define FZB_SLOT_OBJS 17u                /* the project object, then patterns 1 to 16 */
enum { OBJ_PANEL, OBJ_SETTINGS, OBJ_PROJ0, OBJ_NOBJ = OBJ_PROJ0 + FZB_SLOTS * FZB_SLOT_OBJS };
#define APP_STORE_MAP {0xDC000u, 0xFC000u}   /* (the pooled objects' entries are not used) */
#define APP_STORE_POOL
#define APP_STORE_POOL_BASE 0x97000u
#define APP_STORE_POOL_N 69u
#define APP_STORE_POOL_OLD 69u           /* no layout before the pool to move from */
#define APP_STORE_POOL_OBJ0 OBJ_PROJ0
#define APP_STORE_POOL_OBJN (FZB_SLOTS * FZB_SLOT_OBJS)
/* flash erases (the store's and the autosave's) in windows of about 1 ms with the sound running between them, not one
 * silent window of 8 to 17 ms: a save while the sequencer plays keeps time */
#define FM1B_ERASE_SLICED 1

/* the contract: the platform calls these */
void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

/* backup and restore of the whole FM-1 over USB (fm1.toml backup = true; base/web/backup, the emulator's backup part):
 * the settings and the three slots' objects, all or nothing. A restore borrows fzb_io_buf (data.c) */
#define FZB_SLOT_OBJ_LIST(s) OBJ_PROJ0 + (s) * 17u + 0u, OBJ_PROJ0 + (s) * 17u + 1u, OBJ_PROJ0 + (s) * 17u + 2u, \
    OBJ_PROJ0 + (s) * 17u + 3u, OBJ_PROJ0 + (s) * 17u + 4u, OBJ_PROJ0 + (s) * 17u + 5u, OBJ_PROJ0 + (s) * 17u + 6u, \
    OBJ_PROJ0 + (s) * 17u + 7u, OBJ_PROJ0 + (s) * 17u + 8u, OBJ_PROJ0 + (s) * 17u + 9u, OBJ_PROJ0 + (s) * 17u + 10u, \
    OBJ_PROJ0 + (s) * 17u + 11u, OBJ_PROJ0 + (s) * 17u + 12u, OBJ_PROJ0 + (s) * 17u + 13u, OBJ_PROJ0 + (s) * 17u + 14u, \
    OBJ_PROJ0 + (s) * 17u + 15u, OBJ_PROJ0 + (s) * 17u + 16u
#define APP_BACKUP_OBJS {OBJ_SETTINGS, FZB_SLOT_OBJ_LIST(0), FZB_SLOT_OBJ_LIST(1), FZB_SLOT_OBJ_LIST(2)}
#define APP_BACKUP_MAGIC 0x4B425A46u     /* "FZBK" */
#define APP_BACKUP_VERSION 1u
#define APP_BACKUP_WHAT "replaces all three projects"
extern uint8_t fzb_io_buf[];
#define APP_BACKUP_BUF fzb_io_buf
int app_backup_playing(void);
void app_backup_flush(void);
void app_backup_hold(int on);
void app_backup_restored(void);

/* the browser emulator's own exports: the project out and in, a WAV render (app/web.c, app/web/emu/) */
#define APP_WEB

/* the projects as files for a computer (fm1.toml companion = true; app/files.c, docs/FORMAT.md) */
#define APP_FILES
#define APP_FILE_READ_BUSY
#define APP_COMPANION_EXTRAS "fzb=1"

/* the 10 kHz tick: MIDI clock, transport and the sequencer's notes out on time (app.c) */
#define APP_TICK_FAST
void app_tick_fast(void);

/* the host simulator's checks (host/plat_host.c "expect"), commands and reboot */
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
#define APP_HOST_CMD
int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d);
#define APP_HOST_REBOOT
void app_host_reboot(void);
