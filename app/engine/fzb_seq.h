/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* The sequencer: plays a project's patterns into the engine, inside the render, so each hit lands on its frame.
 *
 * Time runs in ticks, 96 to a beat (24 to a sixteenth step). With the internal clock the ticks come from the tempo,
 * in integer arithmetic (1/65536 of a frame), so a render repeats exactly anywhere. With an external clock each MIDI
 * clock pulse is 4 ticks; the 3 between are spread by the measured pulse interval and never run past the next pulse.
 *
 * Each track looks 12 ticks ahead: a step is weighed (step condition, probability) 12 ticks before its place on the
 * grid, so micro-timing can pull it up to 11 ticks early. Swing pushes the off-beat sixteenths late. Ratchets repeat a
 * step 2 to 4 times at 1/2 .. 1/8 of a step. The next pattern (a chain, the song) is settled 12 ticks before the
 * pattern ends, so the next pattern's first step can be early too.
 *
 * Tracks of different lengths loop on their own (polymeters) while a pattern repeats; a change of pattern starts
 * them all together. Conditions count each track's own loops: FIRST is its first pass since play or a change.
 *
 * Use, all from one context (the render), or locked against it:
 *   fzb_seq_init(q, fs)
 *   fzb_seq_play(q, p, from_song) / fzb_seq_stop(q) / fzb_seq_select(q, p, pattern) / fzb_seq_queue(q, list, n)
 *   fzb_seq_clock_in(q, status, offset)        external clock: F8, FA, FB, FC, with their frames in this block
 *   fzb_seq_render(q, p, e, frames)            before fzb_render(e, ...): queues this block's hits in the engine
 *   q->out[0 .. q->nout)                       this block's events for the app: hits (for MIDI out), clock, transport
 */
#ifndef FZB_SEQ_H
#define FZB_SEQ_H
#include "fzb_project.h"

#define FZB_SEQ_PENDING 8u                 /* hits waiting their tick, a track */
#define FZB_SEQ_OUT 96u                    /* events reported a block */
#define FZB_SEQ_CLOCK_IN 32u               /* external clock messages a block */
#define FZB_SEQ_LOOKAHEAD 12u              /* ticks */

enum { FZB_CLOCK_INTERNAL, FZB_CLOCK_EXTERNAL };
enum { FZB_OUT_HIT, FZB_OUT_CLOCK, FZB_OUT_START, FZB_OUT_STOP, FZB_OUT_CONTINUE };

typedef struct {
    uint32_t tick;                         /* when, in ticks since play */
    uint8_t vel, step, pattern, used;
} fzb_seq_hit_t;

typedef struct {
    uint32_t base;                         /* the tick its loop started at */
    uint32_t loop;                         /* passes through its steps, 1 = the first */
    uint32_t pass_end;                     /* the end of the pattern pass its next step belongs to */
    uint8_t next;                          /* the next step to weigh */
    uint8_t pattern;                       /* the pattern its next step belongs to */
    uint8_t shown, shown_pat;              /* the step under the playhead, and its pattern */
    uint32_t shown_grid;
    uint8_t ahead, ahead_pat, has_ahead;   /* the step weighed ahead of the playhead */
    uint32_t ahead_grid;
    fzb_seq_hit_t pend[FZB_SEQ_PENDING];
} fzb_seq_track_t;

typedef struct {
    uint32_t offset;                       /* frame in the block */
    uint8_t type, track, vel;
} fzb_seq_out_t;

typedef struct {
    float fs;
    uint8_t playing;
    uint8_t clock;                         /* FZB_CLOCK_* */
    uint8_t fill;                          /* held: FILL conditions play, NOT FILL ones do not */
    uint8_t solos;                         /* a bit a track */
    uint32_t tick;                         /* the next tick to run */
    /* internal clock */
    int32_t fx_to_tick;                    /* to the next tick from the block's start, 1/65536 frames */
    int32_t fx_per_tick;
    uint16_t tempo10;
    /* the pattern playing, and what comes next */
    uint8_t cur;
    uint8_t next_pat;
    uint8_t decided, change;               /* the next pattern is settled; it is another one (the tracks restart) */
    uint8_t stop_at_end;                   /* the song is over: stop when this pattern ends */
    uint8_t send_start, send_stop, send_cont;   /* transport to report at the next render */
    uint32_t pat_start, pat_end;           /* ticks */
    uint8_t chain[FZB_PATTERNS], chain_len, chain_pos, chain_new;
    uint8_t new_chain[FZB_PATTERNS], new_chain_len;
    uint8_t song_mode, song_row, song_rep;
    uint32_t rng;
    fzb_seq_track_t tr[FZB_TRACKS];
    /* external clock */
    struct {
        uint8_t status;
        uint32_t offset;
    } cin[FZB_SEQ_CLOCK_IN];
    uint32_t ncin;
    int32_t ext_pulse_fx;                  /* frames between pulses, measured and smoothed, 1/65536 frames */
    uint32_t frames;                       /* frames rendered since init (wraps after a day) */
    uint32_t last_pulse;                   /* the frame the last pulse came at */
    uint32_t ext_left;                     /* ticks still to spread before the next pulse */
    int32_t ext_next_fx;                   /* the next spread tick, from the block's start */
    uint8_t ext_armed;                     /* a Start came: the next pulse is tick 0 */
    uint8_t ext_seen;                      /* a pulse has come since the clock was chosen */
    /* out */
    fzb_seq_out_t out[FZB_SEQ_OUT];
    uint32_t nout, dropped;
} fzb_seq_t;

void fzb_seq_init(fzb_seq_t *q, float fs);
void fzb_seq_play(fzb_seq_t *q, const fzb_project_t *p, int from_song);
void fzb_seq_continue(fzb_seq_t *q, const fzb_project_t *p);
void fzb_seq_stop(fzb_seq_t *q);
void fzb_seq_select(fzb_seq_t *q, const fzb_project_t *p, uint32_t pattern);   /* stopped: now; playing: next */
void fzb_seq_queue(fzb_seq_t *q, const uint8_t *patterns, uint32_t n);         /* a chain, from the next pattern */
void fzb_seq_set_clock(fzb_seq_t *q, int source);
void fzb_seq_clock_in(fzb_seq_t *q, uint8_t status, uint32_t offset);
void fzb_seq_render(fzb_seq_t *q, const fzb_project_t *p, fzb_engine_t *e, uint32_t frames);
uint32_t fzb_seq_step_of(const fzb_seq_t *q, const fzb_project_t *p, uint32_t t);   /* the playhead's step on track t */
uint32_t fzb_seq_ext_bpm10(const fzb_seq_t *q);                                     /* the external clock's tempo x10 */
/* live recording: a hit on track t now, velocity 1..127; quantise 1 = on the nearest step, 0 = with its timing.
 * Writes the step into the playing pattern; 0 = written, -1 = not playing */
int fzb_seq_record(fzb_seq_t *q, fzb_project_t *p, uint32_t t, uint32_t vel, int quantise);

#endif
