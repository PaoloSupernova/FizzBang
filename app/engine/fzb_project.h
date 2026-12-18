/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* The project: a kit of eight sounds, the master settings, sixteen patterns and a song. Everything the sequencer
 * plays and the format stores. Pure C99, no platform calls. docs/FORMAT.md describes how it is stored. */
#ifndef FZB_PROJECT_H
#define FZB_PROJECT_H
#include <stdint.h>
#include "fzb_engine.h"

#define FZB_PATTERNS 16u
#define FZB_STEPS 64u
#define FZB_PATTERN_LOCKS 256u         /* step locks a pattern holds (docs/PHASE0_REPORT.md P1) */
#define FZB_SONG_ROWS 64u
#define FZB_NAME_LEN 16u               /* a project's name, NUL included */
#define FZB_SOUND_NAME_LEN 12u         /* a sound's name, NUL included */
#define FZB_TICKS_PER_STEP 24u         /* 96 PPQN, sixteenth-note steps (P5) */
#define FZB_MICRO_MAX 11               /* micro-timing: -11 .. +11 ticks */
#define FZB_RATCHET_RATES 5u

/* ------------------------------------------------------------------------------------------------- a step --- */
/* 32 bits: on 1, accent 1, velocity 7, micro-timing 5 (stored +11), ratchet count 2 (stored -1), ratchet rate 3,
 * probability 7 (0..100 %), step condition 6 */
typedef uint32_t fzb_step_t;
#define FZB_STEP_DEFAULT ((fzb_step_t)((100u << 2) | (11u << 9) | (100u << 19)))

static inline int fzb_step_on(fzb_step_t s) { return (int)(s & 1u); }
static inline int fzb_step_accent(fzb_step_t s) { return (int)(s >> 1 & 1u); }
static inline uint32_t fzb_step_vel(fzb_step_t s) { return s >> 2 & 0x7Fu; }
static inline int32_t fzb_step_micro(fzb_step_t s) { return (int32_t)(s >> 9 & 0x1Fu) - 11; }
static inline uint32_t fzb_step_ratchets(fzb_step_t s) { return (s >> 14 & 3u) + 1u; }
static inline uint32_t fzb_step_rate(fzb_step_t s) { return s >> 16 & 7u; }
static inline uint32_t fzb_step_prob(fzb_step_t s) { return s >> 19 & 0x7Fu; }
static inline uint32_t fzb_step_cond(fzb_step_t s) { return s >> 26 & 0x3Fu; }

static inline fzb_step_t fzb_step_set_on(fzb_step_t s, int on) { return (s & ~1u) | (on ? 1u : 0u); }
static inline fzb_step_t fzb_step_set_accent(fzb_step_t s, int a) { return (s & ~2u) | (a ? 2u : 0u); }
static inline fzb_step_t fzb_step_set_vel(fzb_step_t s, uint32_t v) { return (s & ~(0x7Fu << 2)) | ((v > 127u ? 127u : v) << 2); }
fzb_step_t fzb_step_set_micro(fzb_step_t s, int32_t m);
fzb_step_t fzb_step_set_ratchets(fzb_step_t s, uint32_t count, uint32_t rate);
static inline fzb_step_t fzb_step_set_prob(fzb_step_t s, uint32_t p) { return (s & ~(0x7Fu << 19)) | ((p > 100u ? 100u : p) << 19); }
fzb_step_t fzb_step_set_cond(fzb_step_t s, uint32_t c);
fzb_step_t fzb_step_clean(fzb_step_t s);      /* each field forced into its range */

/* ratchet spacing in ticks, by rate: 1/2, 1/3, 1/4, 1/6, 1/8 of a step */
extern const uint8_t fzb_ratchet_ticks[FZB_RATCHET_RATES];
extern const char *const fzb_ratchet_label[FZB_RATCHET_RATES];

/* step conditions: 0 none, 1 FILL, 2 NOT FILL, 3 FIRST, 4 NOT FIRST, then A:B (plays on loop A of every B), B 2..8 */
enum { FZB_COND_NONE, FZB_COND_FILL, FZB_COND_NOT_FILL, FZB_COND_FIRST, FZB_COND_NOT_FIRST, FZB_COND_AB };
#define FZB_CONDS 40u
void fzb_cond_ab(uint32_t cond, uint32_t *a, uint32_t *b);   /* for cond >= FZB_COND_AB */
uint32_t fzb_cond_of_ab(uint32_t a, uint32_t b);             /* 0 when a, b out of range */
void fzb_cond_label(uint32_t cond, char out[10]);             /* "NONE", "FILL", "NOT FILL", "1ST", "NOT 1ST", "3:4" */
int fzb_cond_plays(uint32_t cond, uint32_t loop, int fill);  /* loop: 1 = the first pass */

/* ----------------------------------------------------------------------------------------------- a pattern --- */
typedef struct {
    uint8_t track, step, param, value;
} fzb_plock_t;

typedef struct {
    uint8_t length;                    /* 1..64 steps */
    uint8_t track_len[FZB_TRACKS];     /* 0 = the pattern's length */
    uint8_t track_swing[FZB_TRACKS];   /* 0 = the project's swing, else 50..75 % */
    uint16_t nlocks;
    fzb_step_t step[FZB_TRACKS][FZB_STEPS];
    fzb_plock_t lock[FZB_PATTERN_LOCKS];   /* sorted by track, step, param; one per (track, step, param) */
} fzb_pattern_t;

void fzb_pattern_init(fzb_pattern_t *p);
uint32_t fzb_pattern_track_len(const fzb_pattern_t *p, uint32_t t);
/* a step's locks into out (at most max), in param order; the count */
uint32_t fzb_pattern_step_locks(const fzb_pattern_t *p, uint32_t t, uint32_t s, fzb_lock_t *out, uint32_t max);
uint32_t fzb_pattern_step_lock_count(const fzb_pattern_t *p, uint32_t t, uint32_t s);
/* set (or replace) a lock; 0 = done, -1 = the pattern's or the step's cap reached */
int fzb_pattern_set_lock(fzb_pattern_t *p, uint32_t t, uint32_t s, uint32_t param, uint32_t value);
void fzb_pattern_clear_lock(fzb_pattern_t *p, uint32_t t, uint32_t s, uint32_t param);
void fzb_pattern_clear_step_locks(fzb_pattern_t *p, uint32_t t, uint32_t s);
void fzb_pattern_clear_track(fzb_pattern_t *p, uint32_t t);
void fzb_pattern_copy_track(fzb_pattern_t *dst, uint32_t dt, const fzb_pattern_t *src, uint32_t st);
void fzb_pattern_sanitise(fzb_pattern_t *p);       /* every field into range, the locks sorted and capped */

/* ----------------------------------------------------------------------------------------------- a project --- */
typedef struct {
    uint8_t pattern;                   /* 0..15 */
    uint8_t repeats;                   /* 1..16 */
} fzb_song_row_t;

typedef struct {
    char name[FZB_NAME_LEN];
    uint16_t tempo10;                  /* beats a minute x 10: 300 .. 3000 */
    uint8_t swing;                     /* 50..75 % */
    uint8_t accent;                    /* velocity an accent adds, 0..127 */
    uint8_t mutes;                     /* a bit a track */
    uint8_t song_len;                  /* rows in use, 0..64 */
    uint8_t song_loop;                 /* 1: the song starts again at its end; 0: it stops */
    uint32_t seed;                     /* step probability's random numbers start from here at each play */
    fzb_master_t master;
    fzb_sound_t kit[FZB_TRACKS];
    char sound_name[FZB_TRACKS][FZB_SOUND_NAME_LEN];
    fzb_song_row_t song[FZB_SONG_ROWS];
    fzb_pattern_t pattern[FZB_PATTERNS];
} fzb_project_t;

void fzb_project_init(fzb_project_t *p);           /* an empty project on the engine's default sounds */
void fzb_project_init_globals(fzb_project_t *p);   /* the same, its patterns left as they are */
void fzb_project_sanitise(fzb_project_t *p);       /* every field into its range: after a load */
void fzb_project_to_engine(const fzb_project_t *p, fzb_engine_t *e);   /* kit, master and tempo into the engine */
int fzb_name_char_ok(char c);                      /* A-Z, 0-9, space, - */

#endif
