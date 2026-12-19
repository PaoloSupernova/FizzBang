/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* An offline render of a project (fzb_offline.h) */
#include "fzb_offline.h"

#define OFFLINE_BLOCK 256u             /* the engine's block on the FM-1 (app.h APP_BLOCK) */

/* the music's frames: steps x 15 s / tempo, in whole frames (integers: no rounding drift over a long song) */
uint32_t fzb_offline_frames(const fzb_project_t *p, uint32_t pattern, int song, uint32_t loops, uint32_t fs)
{
    uint64_t steps = 0, frames;
    uint32_t r;
    if (song && p->song_len) {
        for (r = 0; r < p->song_len && r < FZB_SONG_ROWS; r++)
            steps += (uint64_t)p->song[r].repeats * p->pattern[p->song[r].pattern % FZB_PATTERNS].length;
    } else {
        steps = (uint64_t)(loops < 1u ? 1u : loops > FZB_OFFLINE_LOOPS_MAX ? FZB_OFFLINE_LOOPS_MAX : loops) *
                p->pattern[pattern % FZB_PATTERNS].length;
    }
    frames = (steps * 150u * fs + p->tempo10 / 2u) / (p->tempo10 ? p->tempo10 : 1200u);
    return frames > (uint64_t)FZB_OFFLINE_MAX_S * fs ? FZB_OFFLINE_MAX_S * fs : (uint32_t)frames;
}

uint32_t fzb_offline_begin(fzb_offline_t *o, const fzb_project_t *p, uint32_t pattern, int song, uint32_t loops,
                           uint32_t fs, void *mem, uint32_t mem_bytes)
{
    uint32_t total;
    song = song && p->song_len;
    if (fzb_engine_init(&o->eng, (float)fs, mem, mem_bytes))
        return 0;
    fzb_project_to_engine(p, &o->eng);
    fzb_seq_init(&o->seq, (float)fs);
    if (!song)
        fzb_seq_select(&o->seq, p, pattern % FZB_PATTERNS);
    fzb_seq_play(&o->seq, p, song);
    o->music = fzb_offline_frames(p, pattern, song, loops, fs);
    total = o->music + FZB_OFFLINE_TAIL_S * fs;
    if (total > FZB_OFFLINE_MAX_S * fs)
        total = FZB_OFFLINE_MAX_S * fs;
    o->left = total;
    return total;
}

uint32_t fzb_offline_render(fzb_offline_t *o, const fzb_project_t *p, float *lr, uint32_t max)
{
    uint32_t n = max < o->left ? max : o->left, done = 0;
    while (done < n) {
        uint32_t m = n - done < OFFLINE_BLOCK ? n - done : OFFLINE_BLOCK;
        if (o->music == 0u && o->seq.playing)
            fzb_seq_stop(&o->seq);                      /* the music's end: the tail rings out */
        if (o->music && m > o->music)
            m = o->music;                               /* (a block ends where the music does) */
        fzb_seq_render(&o->seq, p, &o->eng, m);
        fzb_render(&o->eng, lr + 2u * done, m);
        o->music -= m < o->music ? m : o->music;
        done += m;
    }
    o->left -= n;
    return n;
}
