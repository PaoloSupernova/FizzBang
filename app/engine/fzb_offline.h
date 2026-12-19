/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* An offline render of a project: a pattern a number of times, or the song once, then a tail for the delay and
 * reverb, on an engine and a sequencer of its own (the browser emulator's WAV export, app/web.c; tests/fzb_tool.c's
 * render, which the emulator's test compares with it). Pure C99, no allocation: the caller lends the engine's memory.
 *
 *   n = fzb_offline_begin(o, p, pattern, song, loops, fs, mem, mem_bytes)   the frames it will give (0: no memory)
 *   while ((k = fzb_offline_render(o, p, lr, max)) > 0) ...                 up to max frames, stereo interleaved
 *
 * p must not change in between. The music's length is the pattern's steps (loops times) or the song's rows at the
 * project's tempo, counted in whole frames; the tail is FZB_OFFLINE_TAIL_S seconds; the whole is FZB_OFFLINE_MAX_S
 * seconds at most. */
#ifndef FZB_OFFLINE_H
#define FZB_OFFLINE_H
#include <stdint.h>
#include "fzb_engine.h"
#include "fzb_seq.h"
#include "fzb_project.h"

#define FZB_OFFLINE_TAIL_S 2u
#define FZB_OFFLINE_MAX_S 600u
#define FZB_OFFLINE_LOOPS_MAX 64u

typedef struct {
    fzb_engine_t eng;
    fzb_seq_t seq;
    uint32_t music, left;              /* frames of music still to come; frames still to give */
} fzb_offline_t;

uint32_t fzb_offline_frames(const fzb_project_t *p, uint32_t pattern, int song, uint32_t loops, uint32_t fs);
uint32_t fzb_offline_begin(fzb_offline_t *o, const fzb_project_t *p, uint32_t pattern, int song, uint32_t loops,
                           uint32_t fs, void *mem, uint32_t mem_bytes);
uint32_t fzb_offline_render(fzb_offline_t *o, const fzb_project_t *p, float *lr, uint32_t max);

#endif
