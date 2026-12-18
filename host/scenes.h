/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* Test scenes for the engine: a set-up of the kit and master, and hits at given times. The renderer plays them in
 * 256-frame blocks, as the FM-1 does, and the golden tests hash the output. These sounds are test fixtures, not
 * factory content (that is Phase 5). */
#ifndef FZB_SCENES_H
#define FZB_SCENES_H
#include "fzb_engine.h"
#include "fzb_project.h"

#define SCENE_MAX_HITS 1024u

typedef struct {
    double at_s;                   /* host-side only: when, in seconds */
    uint8_t track;
    float vel;
    uint8_t nlocks;
    fzb_lock_t locks[4];
} scene_hit_t;

typedef struct {
    const char *name;
    float secs;
    float tempo;
    uint32_t nhits;
    scene_hit_t hits[SCENE_MAX_HITS];
    fzb_project_t *project;        /* set: the sequencer plays this project (its kit, master and tempo) instead */
    uint8_t from_song;
    uint8_t fill_from, fill_to;    /* the fill held from this bar to that one (0, 0: never) */
} scene_t;

typedef void (*scene_fn)(fzb_engine_t *e, scene_t *s);
typedef struct {
    const char *name;
    scene_fn fn;
} scene_entry_t;

extern const scene_entry_t scenes[];
extern const uint32_t scene_count;

#endif
