/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* The autosave scratch area (docs/PHASE0_REPORT.md P7): two copies in flash, A and B, each a run of 4 KiB sectors.
 * A save goes to the copy that is not current: erase it, append the data, read it all back and check its CRC-32, and
 * only then write its 32-byte head, which makes it current. A power cut at any point leaves the other copy current,
 * whole. Bytes 0xF00..0xF07 of each sector stay erased: fm1-base's update loader reads them as a possible update
 * record in the windows the scratch uses (PLAT_XDATA1).
 *
 * Pure C99: the flash comes through three calls the app gives (on the FM-1, fm1-base's plat_data_*; in tests, a model
 * that can lose power at any step). Each call into this module does a bounded amount of work, so the app can spread a
 * save over its main loop: begin, erase_step until it returns 0, append as often as needed, commit. */
#ifndef FZB_SCRATCH_H
#define FZB_SCRATCH_H
#include <stdint.h>

#define FZB_FLASH_SECTOR 4096u
#define FZB_SCRATCH_GAP 0xF00u                 /* .. 0xF07, in each sector: left erased */
#define FZB_SCRATCH_GAP_LEN 8u
#define FZB_SCRATCH_HEAD 32u

typedef struct {
    int (*erase)(void *ctx, uint32_t off);                              /* the 4 KiB sector at off: 0 = done */
    int (*write)(void *ctx, uint32_t off, const void *src, uint32_t n); /* inside one sector: 0 = done */
    int (*read)(void *ctx, uint32_t off, void *dst, uint32_t n);        /* 0 = done */
    void *ctx;
} fzb_flash_t;

enum { FZB_SCR_IDLE, FZB_SCR_ERASING, FZB_SCR_WRITING, FZB_SCR_FAILED };

typedef struct {
    fzb_flash_t fl;
    uint32_t base[2], sectors;
    int cur;                                   /* the current copy, -1 none */
    uint32_t seq[2], len[2], tag[2];
    /* a save under way */
    uint8_t state;
    int tgt;
    uint32_t esec, wpos, crc;
} fzb_scratch_t;

/* the area: copy A at a, copy B at b, `sectors` each; finds the current copy (checks both heads and data CRCs) */
void fzb_scratch_open(fzb_scratch_t *s, const fzb_flash_t *fl, uint32_t a, uint32_t b, uint32_t sectors);
uint32_t fzb_scratch_capacity(const fzb_scratch_t *s);          /* data bytes a copy holds */
int fzb_scratch_has(const fzb_scratch_t *s, uint32_t *len, uint32_t *tag);   /* 1: a current copy, its length, tag */
int fzb_scratch_read(fzb_scratch_t *s, uint32_t off, void *dst, uint32_t n); /* the current copy's data: 0 = read */

void fzb_scratch_begin(fzb_scratch_t *s);
int fzb_scratch_erase_step(fzb_scratch_t *s);  /* one sector: 1 more to erase, 0 all erased, < 0 failed */
int fzb_scratch_append(fzb_scratch_t *s, const void *src, uint32_t n);   /* 0, -1 full or failed */
/* or, for data that comes in pieces (an import over USB): erase only the sectors the next n bytes need, then append
 * them; commit as soon as the data is all there (the sectors past it stay as they were). 0 = ready */
int fzb_scratch_prepare(fzb_scratch_t *s, uint32_t n);
int fzb_scratch_commit(fzb_scratch_t *s, uint32_t tag);         /* verify, then the head: 0 = current now */
void fzb_scratch_abandon(fzb_scratch_t *s);    /* a save given up: the current copy stays */

#endif
