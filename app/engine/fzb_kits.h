/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* The factory kits (the .kit files in kits/, compiled by tools/gen_kits.py into fzb_kits_data.h): kit 0 is the Init kit, the
 * others each come with a demo, a project of patterns and a song. Pure C99, data in flash, no allocation. */
#ifndef FZB_KITS_H
#define FZB_KITS_H
#include <stdint.h>
#include "fzb_project.h"

#define FZB_KIT_INIT 0u

typedef struct {
    uint8_t track, step;
    uint32_t value;                    /* fzb_step_t */
} fzb_kit_step_t;

typedef struct {
    uint8_t index, length, track_len[FZB_TRACKS], track_swing[FZB_TRACKS];
    uint16_t first_step, nsteps, first_lock, nlocks;
} fzb_kit_pattern_t;

typedef struct {
    char name[FZB_SOUND_NAME_LEN];
    uint8_t p[FZB_P_COUNT];
    fzb_macro_target_t macro[FZB_MACROS][FZB_MACRO_TARGETS];
} fzb_kit_sound_t;

typedef struct {
    const char *name, *style;
    uint16_t tempo10;
    uint8_t swing, accent, mutes, loop;
    uint32_t seed;
    uint8_t master[FZB_M_COUNT];
    const fzb_kit_sound_t *sound;      /* eight */
    const fzb_kit_pattern_t *pattern;
    uint8_t npatterns;
    const fzb_kit_step_t *steps;
    const fzb_plock_t *locks;
    const fzb_song_row_t *song;
    uint8_t song_len;
} fzb_kit_t;

uint32_t fzb_kit_count(void);                      /* the Init kit and the factory kits */
const fzb_kit_t *fzb_kit(uint32_t k);              /* 0 when k is past the last */
/* track t's sound of kit k, and its name */
void fzb_kit_sound(uint32_t k, uint32_t t, fzb_sound_t *s, char name[FZB_SOUND_NAME_LEN]);
void fzb_kit_load(uint32_t k, fzb_project_t *p);   /* the kit's sounds, their names and its master: patterns stay */
void fzb_kit_demo(uint32_t k, fzb_project_t *p);   /* the kit's demo, whole: a project named after the kit */

#endif
