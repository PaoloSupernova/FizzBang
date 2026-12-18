/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* The engine: triggers queued at frame offsets, eight tracks (voice, filter, drive, then level, pan and post-fader
 * sends), and the master chain in the order docs/PHASE0_REPORT.md P6 set: the dry sum with the delay and reverb
 * returns, then bitcrush, compressor and limiter. Work happens in chunks of at most FZB_CHUNK frames, cut short at
 * each trigger, so a hit lands on its exact frame. */
#include "fzb_dsp.h"

static const uint16_t REV_LEN[FZB_REV_LINES] = {1031, 1327, 1523, 1777, 1999, 2239, 2477, 2741};   /* at 44.1 kHz */
static const uint16_t AP_LEN[2] = {142, 379};

static uint32_t scaled(uint32_t n, float fs)
{
    uint32_t m = (uint32_t)((float)n * fs * (1.0f / 44100.0f)) | 1u;
    return m < 3u ? 3u : m;
}
static uint32_t delay_len(float fs) { return (uint32_t)(FZB_DELAY_MAX_S * fs) + 3u; }
static uint32_t pre_len(float fs) { return (uint32_t)(0.1f * fs) + 2u; }

static uint32_t line_samples(float fs)
{
    uint32_t n = 2u * delay_len(fs) + pre_len(fs), k;
    for (k = 0; k < FZB_REV_LINES; k++)
        n += scaled(REV_LEN[k], fs);
    n += scaled(AP_LEN[0], fs) + scaled(AP_LEN[1], fs);
    return n;
}

uint32_t fzb_engine_mem_bytes(float fs)
{
    return line_samples(fs) * (uint32_t)sizeof(int16_t);
}

static void zero(void *p, uint32_t n)
{
    uint8_t *b = (uint8_t *)p;
    while (n--)
        *b++ = 0;
}

static void master_prepare(fzb_engine_t *e)
{
    fzb_delay_prepare(e);
    fzb_reverb_prepare(e);
    fzb_crush_prepare(e);
    fzb_comp_prepare(e);
    e->master_gen_used = e->master_gen;
}

int fzb_engine_init(fzb_engine_t *e, float fs, void *mem, uint32_t mem_bytes)
{
    int16_t *m = (int16_t *)mem;
    uint32_t k;
    if (!e || fs < 8000.0f || fs > 192000.0f || !mem || mem_bytes < fzb_engine_mem_bytes(fs))
        return -1;
    zero(e, (uint32_t)sizeof *e);
    zero(mem, fzb_engine_mem_bytes(fs));
    fzb_tables_init();
    e->fs = fs;
    e->tempo = 120.0f;
    e->rng = 0x9E3779B9u;
    for (k = 0; k < FZB_TRACKS; k++)
        fzb_sound_init(&e->sound[k]);
    fzb_master_init(&e->master);

    e->delay.len = delay_len(fs);
    e->delay.l = m;
    m += e->delay.len;
    e->delay.r = m;
    m += e->delay.len;
    for (k = 0; k < FZB_REV_LINES; k++) {
        e->reverb.len[k] = scaled(REV_LEN[k], fs);
        e->reverb.line[k] = m;
        m += e->reverb.len[k];
    }
    for (k = 0; k < 2; k++) {
        e->reverb.ap_len[k] = scaled(AP_LEN[k], fs);
        e->reverb.ap[k] = m;
        m += e->reverb.ap_len[k];
    }
    e->reverb.pre_len = pre_len(fs);
    e->reverb.pre = m;

    fzb_limiter_init(&e->lim, fs);
    e->comp.gain = e->comp.gain_to = 1.0f;
    master_prepare(e);
    e->delay.d = e->delay.d_to;
    return 0;
}

void fzb_engine_seed(fzb_engine_t *e, uint32_t seed)
{
    e->rng = seed ? seed : 0x9E3779B9u;
}

void fzb_set_tempo(fzb_engine_t *e, float bpm)
{
    e->tempo = fm_clampf(bpm, 20.0f, 300.0f);
    e->master_gen++;
}

int fzb_trigger(fzb_engine_t *e, int t, float vel, const fzb_lock_t *locks, uint32_t n, uint32_t offset)
{
    fzb_event_t *ev;
    uint32_t i, at;
    if (t < 0 || t >= FZB_TRACKS || n > FZB_STEP_LOCKS || (n && !locks) || e->nev >= FZB_MAX_EVENTS) {
        e->dropped++;
        return -1;
    }
    at = e->nev;                                /* after every event at or before this offset: arrival order kept */
    while (at > 0u && e->ev[at - 1u].offset > offset) {
        e->ev[at] = e->ev[at - 1u];
        at--;
    }
    ev = &e->ev[at];
    ev->offset = offset;
    ev->track = (uint8_t)t;
    ev->vel = fm_clampf(vel, 0.0f, 1.0f);
    ev->nlocks = (uint8_t)n;
    for (i = 0; i < n; i++)
        ev->locks[i] = locks[i];
    e->nev++;
    return 0;
}

static void start(fzb_engine_t *e, const fzb_event_t *ev)
{
    int t = ev->track, u;
    uint8_t g;
    fzb_voice_start(e, t, ev);
    g = e->voice[t].eff[FZB_P_CHOKE];
    if (!g)
        return;
    for (u = 0; u < FZB_TRACKS; u++) {
        fzb_voice_t *o = &e->voice[u];
        if (u != t && o->active && o->eff[FZB_P_CHOKE] == g) {
            fzb_env_choke(&o->aenv, e->fs);
            fzb_env_choke(&o->nenv, e->fs);
        }
    }
}

static void chunk(fzb_engine_t *e, float *lr, uint32_t n)
{
    uint32_t i;
    int t;
    float inv_n = 1.0f / (float)n;
    for (i = 0; i < n; i++)
        e->dry_l[i] = e->dry_r[i] = e->dly_l[i] = e->dly_r[i] = e->rev[i] = 0.0f;

    for (t = 0; t < FZB_TRACKS; t++) {
        fzb_voice_t *v = &e->voice[t];
        float *x = e->vbuf, gl, gr, gd, gv, dgl, dgr, dgd, dgv;
        int alive;
        if (!v->active && !v->tail)
            continue;
        if (v->active) {
            fzb_voice_render(e, t, x, n);
        } else {
            for (i = 0; i < n; i++)
                x[i] = 0.0f;
        }
        alive = fzb_filter_chunk(e, v, x, n);
        fzb_drive_chunk(v, x, n);
        v->tail = (uint8_t)(!v->active && alive);

        gl = v->gl, gr = v->gr, gd = v->gd, gv = v->gv;
        dgl = (v->gl_to - gl) * inv_n;
        dgr = (v->gr_to - gr) * inv_n;
        dgd = (v->gd_to - gd) * inv_n;
        dgv = (v->gv_to - gv) * inv_n;
        for (i = 0; i < n; i++) {
            float l, r;
            gl += dgl;
            gr += dgr;
            gd += dgd;
            gv += dgv;
            l = x[i] * gl;
            r = x[i] * gr;
            e->dry_l[i] += l;
            e->dry_r[i] += r;
            e->dly_l[i] += l * gd;
            e->dly_r[i] += r * gd;
            e->rev[i] += (l + r) * 0.5f * gv;
        }
        v->gl = v->gl_to;
        v->gr = v->gr_to;
        v->gd = v->gd_to;
        v->gv = v->gv_to;
    }

    fzb_delay_chunk(e, n);
    fzb_reverb_chunk(e, n);
    fzb_crush_chunk(e, n);
    fzb_comp_chunk(e, n);
    fzb_limiter_chunk(e, lr, n);
}

void fzb_render(fzb_engine_t *e, float *lr, uint32_t frames)
{
    uint32_t pos = 0, ei = 0, k, left;
    e->comp.gr_db = 0.0f;
    if (e->master_gen != e->master_gen_used)
        master_prepare(e);
    while (pos < frames) {
        uint32_t n;
        while (ei < e->nev && e->ev[ei].offset <= pos)
            start(e, &e->ev[ei++]);
        n = frames - pos < FZB_CHUNK ? frames - pos : FZB_CHUNK;
        if (ei < e->nev && e->ev[ei].offset - pos < n)
            n = e->ev[ei].offset - pos;
        chunk(e, lr + 2u * pos, n);
        pos += n;
    }
    left = e->nev - ei;                         /* triggers for a later render keep their place */
    for (k = 0; k < left; k++) {
        e->ev[k] = e->ev[ei + k];
        e->ev[k].offset -= frames;
    }
    e->nev = left;
}

int fzb_track_active(const fzb_engine_t *e, int t)
{
    return t >= 0 && t < FZB_TRACKS && (e->voice[t].active || e->voice[t].tail);
}

float fzb_comp_gr_db(const fzb_engine_t *e)
{
    return e->comp.gr_db;
}
