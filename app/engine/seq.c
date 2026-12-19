/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* The sequencer (fzb_seq.h says how it keeps time). Integer ticks, a lookahead of 12 ticks a track, hits queued in
 * the engine at their frames. */
#include "fzb_seq.h"

#define TPS FZB_TICKS_PER_STEP
#define LA FZB_SEQ_LOOKAHEAD

static void out_ev(fzb_seq_t *q, uint32_t offset, uint8_t type, uint8_t track, uint8_t vel)
{
    if (q->nout >= FZB_SEQ_OUT) {
        q->dropped++;
        return;
    }
    q->out[q->nout].offset = offset;
    q->out[q->nout].type = type;
    q->out[q->nout].track = track;
    q->out[q->nout].vel = vel;
    q->nout++;
}

static uint32_t rng(fzb_seq_t *q)
{
    uint32_t x = q->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    q->rng = x;
    return x;
}

static uint32_t pat_len_ticks(const fzb_project_t *p, uint32_t pat)
{
    uint32_t n = p->pattern[pat % FZB_PATTERNS].length;
    return (n < 1u ? 1u : n > FZB_STEPS ? FZB_STEPS : n) * TPS;
}

void fzb_seq_init(fzb_seq_t *q, float fs)
{
    uint8_t *b = (uint8_t *)q;
    uint32_t i;
    for (i = 0; i < (uint32_t)sizeof *q; i++)
        b[i] = 0;
    q->fs = fs;
    q->clock = FZB_CLOCK_INTERNAL;
    q->rng = 1;
    q->ext_pulse_fx = (int32_t)(fs * (60.0f / (120.0f * 24.0f)) * 65536.0f);   /* 120 BPM until measured */
}

static void clear_pending(fzb_seq_t *q)
{
    uint32_t t, k;
    for (t = 0; t < FZB_TRACKS; t++) {
        for (k = 0; k < FZB_SEQ_PENDING; k++)
            q->tr[t].pend[k].used = 0;
        q->tr[t].has_ahead = 0;
    }
}

static void restart_track(fzb_seq_track_t *tr, uint32_t pattern, uint32_t at, uint32_t pass_end)
{
    tr->base = at;
    tr->loop = 1;
    tr->next = 0;
    tr->pattern = (uint8_t)pattern;
    tr->pass_end = pass_end;
}

static void begin(fzb_seq_t *q, const fzb_project_t *p, uint32_t pattern)
{
    uint32_t t;
    q->cur = (uint8_t)pattern;
    q->tick = 0;
    q->pat_start = 0;
    q->pat_end = pat_len_ticks(p, pattern);
    q->decided = q->change = q->stop_at_end = 0;
    q->rng = p->seed ? p->seed : 1u;
    clear_pending(q);
    for (t = 0; t < FZB_TRACKS; t++) {
        restart_track(&q->tr[t], pattern, 0, q->pat_end);
        q->tr[t].shown = 0;
        q->tr[t].shown_pat = (uint8_t)pattern;
        q->tr[t].shown_grid = 0;
    }
    q->fx_to_tick = 0;
    q->ext_left = 0;
}

void fzb_seq_play(fzb_seq_t *q, const fzb_project_t *p, int from_song)
{
    uint32_t pattern = q->cur;
    q->song_mode = (uint8_t)(from_song && p->song_len > 0u);
    if (q->song_mode) {
        q->song_row = 0;
        q->song_rep = 0;
        pattern = p->song[0].pattern % FZB_PATTERNS;
    } else if (q->chain_len) {
        q->chain_pos = 0;
        pattern = q->chain[0];
    }
    begin(q, p, pattern);
    q->playing = 1;
    q->send_start = 1;
    q->ext_armed = q->clock == FZB_CLOCK_EXTERNAL;
}

void fzb_seq_continue(fzb_seq_t *q, const fzb_project_t *p)
{
    (void)p;
    if (q->playing)
        return;
    q->playing = 1;
    q->send_cont = 1;
    q->ext_armed = 0;
}

void fzb_seq_stop(fzb_seq_t *q)
{
    if (q->playing)
        q->send_stop = 1;
    q->playing = 0;
    clear_pending(q);
}

void fzb_seq_select(fzb_seq_t *q, const fzb_project_t *p, uint32_t pattern)
{
    uint8_t one = (uint8_t)(pattern % FZB_PATTERNS);
    (void)p;
    fzb_seq_queue(q, &one, 1);
}

void fzb_seq_queue(fzb_seq_t *q, const uint8_t *patterns, uint32_t n)
{
    uint32_t i;
    if (n < 1u)
        return;
    if (n > FZB_PATTERNS)
        n = FZB_PATTERNS;
    if (!q->playing) {
        for (i = 0; i < n; i++)
            q->chain[i] = (uint8_t)(patterns[i] % FZB_PATTERNS);
        q->chain_len = (uint8_t)n;
        q->chain_pos = 0;
        q->chain_new = 0;
        q->cur = q->chain[0];
        return;
    }
    for (i = 0; i < n; i++)
        q->new_chain[i] = (uint8_t)(patterns[i] % FZB_PATTERNS);
    q->new_chain_len = (uint8_t)n;
    q->chain_new = 1;
}

void fzb_seq_set_clock(fzb_seq_t *q, int source)
{
    q->clock = (uint8_t)(source == FZB_CLOCK_EXTERNAL ? FZB_CLOCK_EXTERNAL : FZB_CLOCK_INTERNAL);
    q->ext_seen = 0;
    q->ext_left = 0;
}

/* what plays after this pattern: the song's next row, a new chain, the chain's next pattern, or this one again */
static void decide(fzb_seq_t *q, const fzb_project_t *p)
{
    uint32_t nxt = q->cur;
    if (q->decided)
        return;
    if (q->song_mode) {
        uint32_t len = p->song_len < FZB_SONG_ROWS ? p->song_len : FZB_SONG_ROWS;
        uint32_t row = q->song_row % FZB_SONG_ROWS, rep = q->song_rep + 1u;
        if (!len) {
            q->stop_at_end = 1;                    /* the song emptied while it played: this pattern ends it */
        } else {
            if (rep >= p->song[row].repeats) {
                rep = 0;
                row++;
                if (row >= len) {                  /* (also a song shortened past this row while it played) */
                    if (p->song_loop) {
                        row = 0;
                    } else {
                        row = len - 1u;
                        q->stop_at_end = 1;
                    }
                }
            }
            q->song_row = (uint8_t)row;
            q->song_rep = (uint8_t)rep;
            nxt = p->song[row].pattern % FZB_PATTERNS;
        }
    } else if (q->chain_new) {
        uint32_t i;
        for (i = 0; i < q->new_chain_len; i++)
            q->chain[i] = q->new_chain[i];
        q->chain_len = q->new_chain_len;
        q->chain_pos = 0;
        q->chain_new = 0;
        nxt = q->chain[0];
    } else if (q->chain_len > 1u) {
        q->chain_pos = (uint8_t)((q->chain_pos + 1u) % q->chain_len);
        nxt = q->chain[q->chain_pos];
    } else if (q->chain_len == 1u) {
        nxt = q->chain[0];
    }
    q->next_pat = (uint8_t)nxt;
    q->change = nxt != q->cur;
    q->decided = 1;
}

static void stop_now(fzb_seq_t *q, uint32_t off)
{
    q->playing = 0;
    clear_pending(q);
    out_ev(q, off, FZB_OUT_STOP, 0, 0);
}

static void add_hit(fzb_seq_t *q, fzb_seq_track_t *tr, uint32_t tick, uint32_t vel, uint32_t step, uint32_t pattern)
{
    uint32_t k;
    for (k = 0; k < FZB_SEQ_PENDING; k++)
        if (!tr->pend[k].used) {
            tr->pend[k].tick = tick;
            tr->pend[k].vel = (uint8_t)vel;
            tr->pend[k].step = (uint8_t)step;
            tr->pend[k].pattern = (uint8_t)pattern;
            tr->pend[k].used = 1;
            return;
        }
    q->dropped++;
}

/* weigh a step 12 ticks ahead: its condition and probability now, its hits queued at their ticks */
static void weigh(fzb_seq_t *q, const fzb_project_t *p, uint32_t t, uint32_t now, uint32_t s, uint32_t grid)
{
    fzb_seq_track_t *tr = &q->tr[t];
    const fzb_pattern_t *pat = &p->pattern[tr->pattern];
    fzb_step_t st = pat->step[t][s];
    uint32_t prob, vel, swing, k, count, gap;
    int32_t fire;
    tr->ahead = (uint8_t)s;
    tr->ahead_pat = tr->pattern;
    tr->ahead_grid = grid;
    tr->has_ahead = 1;
    if (!fzb_step_on(st) || !fzb_cond_plays(fzb_step_cond(st), tr->loop, q->fill))
        return;
    prob = fzb_step_prob(st);
    if (prob < 100u && rng(q) % 100u >= prob)
        return;
    vel = fzb_step_vel(st) + (fzb_step_accent(st) ? p->accent : 0u);
    vel = vel < 1u ? 1u : vel > 127u ? 127u : vel;
    swing = pat->track_swing[t] ? pat->track_swing[t] : p->swing;
    fire = (int32_t)grid + fzb_step_micro(st);
    if ((grid / TPS) & 1u)
        fire += (int32_t)(((swing - 50u) * TPS + 25u) / 50u);   /* the off-beat sixteenth, late */
    if (fire < (int32_t)now)
        fire = (int32_t)now;                    /* at the start of play: no earlier than now */
    count = fzb_step_ratchets(st);
    gap = fzb_ratchet_ticks[fzb_step_rate(st)];
    for (k = 0; k < count; k++)
        add_hit(q, tr, (uint32_t)fire + k * gap, vel, s, tr->pattern);
}

static void look_ahead(fzb_seq_t *q, const fzb_project_t *p, uint32_t t, uint32_t now)
{
    fzb_seq_track_t *tr = &q->tr[t];
    for (;;) {
        uint32_t grid = tr->base + (uint32_t)tr->next * TPS, len;
        if (grid > now + LA)
            break;
        if (grid >= tr->pass_end) {             /* into the next pass of the pattern */
            decide(q, p);
            if (q->stop_at_end)
                break;
            if (q->change)
                restart_track(tr, q->next_pat, tr->pass_end, tr->pass_end + pat_len_ticks(p, q->next_pat));
            else
                tr->pass_end += pat_len_ticks(p, q->next_pat);
            continue;
        }
        weigh(q, p, t, now, tr->next, grid);
        len = fzb_pattern_track_len(&p->pattern[tr->pattern], t);
        if (++tr->next >= len) {
            tr->next = 0;
            tr->base += len * TPS;
            tr->loop++;
        }
    }
}

static void run_tick(fzb_seq_t *q, const fzb_project_t *p, fzb_engine_t *e, uint32_t off)
{
    uint32_t now = q->tick, t, k;
    fzb_lock_t locks[FZB_STEP_LOCKS];
    if (now == q->pat_end) {                    /* the next pass of the pattern */
        decide(q, p);
        if (q->stop_at_end) {
            stop_now(q, off);
            return;
        }
        q->cur = q->next_pat;
        q->pat_start = q->pat_end;
        q->pat_end += pat_len_ticks(p, q->cur);
        q->decided = 0;
        q->change = 0;
    }
    if (!q->decided && now + LA >= q->pat_end)
        decide(q, p);
    if (q->send_start) {
        out_ev(q, off, FZB_OUT_START, 0, 0);
        q->send_start = 0;
    }
    for (t = 0; t < FZB_TRACKS; t++)
        look_ahead(q, p, t, now);
    for (t = 0; t < FZB_TRACKS; t++) {
        fzb_seq_track_t *tr = &q->tr[t];
        int muted = (p->mutes >> t & 1u) || (q->solos && !(q->solos >> t & 1u));
        if (tr->has_ahead && now >= tr->ahead_grid) {
            tr->shown = tr->ahead;
            tr->shown_pat = tr->ahead_pat;
            tr->shown_grid = tr->ahead_grid;
            tr->has_ahead = 0;
        }
        for (k = 0; k < FZB_SEQ_PENDING; k++) {
            fzb_seq_hit_t *h = &tr->pend[k];
            uint32_t n;
            if (!h->used || h->tick != now)
                continue;
            h->used = 0;
            if (muted)
                continue;
            n = fzb_pattern_step_locks(&p->pattern[h->pattern], t, h->step, locks, FZB_STEP_LOCKS);
            fzb_trigger(e, (int)t, (float)h->vel * (1.0f / 127.0f), locks, n, off);
            out_ev(q, off, FZB_OUT_HIT, (uint8_t)t, h->vel);
        }
    }
    if (q->clock == FZB_CLOCK_INTERNAL && now % 4u == 0u)
        out_ev(q, off, FZB_OUT_CLOCK, 0, 0);
    q->tick = now + 1u;
}

static void tempo(fzb_seq_t *q, const fzb_project_t *p)
{
    if (p->tempo10 == q->tempo10 && q->fx_per_tick)
        return;
    q->tempo10 = p->tempo10;
    q->fx_per_tick = (int32_t)(q->fs * 600.0f / ((float)q->tempo10 * 96.0f) * 65536.0f + 0.5f);
}

static uint32_t ceil_fx(int32_t fx) { return fx <= 0 ? 0u : (uint32_t)((fx + 65535) / 65536); }

/* external clock: the spread ticks before frame `limit_fx` (1/65536 frames from the block's start) */
static void ext_spread(fzb_seq_t *q, const fzb_project_t *p, fzb_engine_t *e, int32_t limit_fx, uint32_t frames)
{
    while (q->ext_left && q->ext_next_fx < limit_fx && ceil_fx(q->ext_next_fx) < frames) {
        if (q->playing && !q->ext_armed)
            run_tick(q, p, e, ceil_fx(q->ext_next_fx));
        q->ext_left--;
        q->ext_next_fx += q->ext_pulse_fx / 4;
    }
}

static void ext_message(fzb_seq_t *q, const fzb_project_t *p, fzb_engine_t *e, uint8_t st, uint32_t off, uint32_t frames)
{
    switch (st) {
    case 0xF8: {
        uint32_t at = q->frames + off, iv = at - q->last_pulse;
        while (q->ext_left) {                   /* the last pulse's spread ticks not yet run: now, at this pulse */
            if (q->playing && !q->ext_armed)
                run_tick(q, p, e, off);
            q->ext_left--;
        }
        if (q->ext_seen && iv > 0u && iv < 65536u) {
            int32_t m = (int32_t)(iv << 16);
            q->ext_pulse_fx += (m - q->ext_pulse_fx) / 4;   /* smoothed */
        }
        q->ext_seen = 1;
        q->last_pulse = at;
        if (q->playing) {
            q->ext_armed = 0;
            run_tick(q, p, e, off);
            q->ext_left = 3;
            q->ext_next_fx = (int32_t)(off << 16) + q->ext_pulse_fx / 4;
        }
        break;
    }
    case 0xFA:
        q->clock = FZB_CLOCK_EXTERNAL;
        fzb_seq_play(q, p, q->song_mode);
        q->send_start = 0;                      /* the transport came from outside: not sent back */
        break;
    case 0xFB:
        fzb_seq_continue(q, p);
        q->send_cont = 0;
        break;
    case 0xFC:
        fzb_seq_stop(q);
        q->send_stop = 0;
        break;
    default:
        break;
    }
    (void)frames;
}

void fzb_seq_clock_in(fzb_seq_t *q, uint8_t status, uint32_t offset)
{
    if (q->ncin < FZB_SEQ_CLOCK_IN) {
        q->cin[q->ncin].status = status;
        q->cin[q->ncin].offset = offset;
        q->ncin++;
    }
}

void fzb_seq_render(fzb_seq_t *q, const fzb_project_t *p, fzb_engine_t *e, uint32_t frames)
{
    q->nout = 0;
    if (q->send_stop) {
        out_ev(q, 0, FZB_OUT_STOP, 0, 0);
        q->send_stop = 0;
    }
    if (q->send_cont) {
        out_ev(q, 0, FZB_OUT_CONTINUE, 0, 0);
        q->send_cont = 0;
    }
    if (q->clock == FZB_CLOCK_INTERNAL) {
        tempo(q, p);
        if (q->playing) {
            while (q->playing && ceil_fx(q->fx_to_tick) < frames) {
                run_tick(q, p, e, ceil_fx(q->fx_to_tick));
                q->fx_to_tick += q->fx_per_tick;
            }
            q->fx_to_tick -= (int32_t)(frames << 16);
        }
        q->ncin = 0;
    } else {
        uint32_t i;
        for (i = 0; i < q->ncin; i++) {
            uint32_t off = q->cin[i].offset < frames ? q->cin[i].offset : frames - 1u;
            ext_spread(q, p, e, (int32_t)(off << 16), frames);
            ext_message(q, p, e, q->cin[i].status, off, frames);
        }
        q->ncin = 0;
        ext_spread(q, p, e, (int32_t)(frames << 16), frames);
        if (q->ext_left)
            q->ext_next_fx -= (int32_t)(frames << 16);
    }
    q->frames += frames;
}

uint32_t fzb_seq_step_of(const fzb_seq_t *q, const fzb_project_t *p, uint32_t t)
{
    (void)p;
    return t < FZB_TRACKS ? q->tr[t].shown : 0u;
}

uint32_t fzb_seq_ext_bpm10(const fzb_seq_t *q)
{
    float frames = (float)q->ext_pulse_fx * (1.0f / 65536.0f);
    return frames > 0.0f ? (uint32_t)(q->fs * 600.0f / (frames * 24.0f) + 0.5f) : 0u;
}

int fzb_seq_record(fzb_seq_t *q, fzb_project_t *p, uint32_t t, uint32_t vel, int quantise)
{
    fzb_seq_track_t *tr;
    uint32_t now, rel, s, pat, k;
    int32_t micro;
    if (!q->playing || t >= FZB_TRACKS || q->tick == 0u)
        return -1;
    tr = &q->tr[t];
    now = q->tick - 1u;
    rel = now - tr->shown_grid;
    if (rel >= TPS / 2u && tr->has_ahead) {     /* nearer the next step: it has been weighed already */
        s = tr->ahead;
        pat = tr->ahead_pat;
        micro = (int32_t)rel - (int32_t)TPS;
        for (k = 0; k < FZB_SEQ_PENDING; k++)   /* if it was on, its hits are queued: this hit replaces them */
            if (tr->pend[k].used && tr->pend[k].step == s && tr->pend[k].pattern == pat)
                tr->pend[k].used = 0;
    } else {
        s = tr->shown;
        pat = tr->shown_pat;
        micro = (int32_t)rel;
    }
    {
        fzb_step_t st = p->pattern[pat].step[t][s];
        st = fzb_step_set_on(st, 1);
        st = fzb_step_set_vel(st, vel < 1u ? 1u : vel);
        st = fzb_step_set_accent(st, 0);
        st = fzb_step_set_micro(st, quantise ? 0 : micro);
        p->pattern[pat].step[t][s] = st;
    }
    return 0;
}
