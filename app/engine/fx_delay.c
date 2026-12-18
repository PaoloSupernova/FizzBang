/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* The master delay: stereo, tempo divisions or free time, feedback through a tone filter, optional ping-pong.
 * Lines are int16 with 6 dB of headroom. A change of time glides (the read point slews), as tape would. */
#include "fzb_dsp.h"

#define DLY_MIN_S 0.01f

void fzb_delay_prepare(fzb_engine_t *e)
{
    fzb_delay_t *d = &e->delay;
    const uint8_t *m = e->master.p;
    float secs, tone, fc;
    if (m[FZB_M_DLY_SYNC])
        secs = fzb_delay_div_beats[m[FZB_M_DLY_DIV] & 15u] * 60.0f / e->tempo;
    else
        secs = DLY_MIN_S * fm_exp2f(fzb_u(m[FZB_M_DLY_TIME]) * 6.64385619f);   /* 10 ms .. 1 s */
    d->d_to = secs * e->fs;
    if (d->d_to > (float)(d->len - 2u))
        d->d_to = (float)(d->len - 2u);         /* longer than the lines hold: the longest they do */
    if (d->d_to < 1.0f)
        d->d_to = 1.0f;
    d->fb = fzb_u(m[FZB_M_DLY_FEEDBACK]) * 0.97f;
    tone = (float)m[FZB_M_DLY_TONE];
    if (tone < 64.0f) {
        d->tone_hp = 0;
        fc = 1000.0f * fm_exp2f(tone * (4.32192809f / 63.0f));                 /* low-pass 1 .. 20 kHz */
    } else {
        d->tone_hp = 1;
        fc = 20.0f * fm_exp2f((tone - 64.0f) * (6.64385619f / 63.0f));         /* high-pass 20 Hz .. 2 kHz */
    }
    d->tone_a = 1.0f - fm_expf(-FM_TWO_PI * fc / e->fs);
    d->pingpong = m[FZB_M_DLY_PINGPONG] ? 1u : 0u;
    d->level = fzb_sq(fzb_u(m[FZB_M_DLY_LEVEL]) * 1.27f);                     /* 100 = unity */
}

static inline float rd(const int16_t *b, uint32_t len, uint32_t w, float dl)
{
    float pos = (float)w - dl;
    int32_t i;
    float f;
    if (pos < 0.0f)
        pos += (float)len;
    i = (int32_t)pos;
    f = pos - (float)i;
    {
        uint32_t a = (uint32_t)i, b2 = a + 1u >= len ? 0u : a + 1u;
        return ((float)b[a] + f * (float)(b[b2] - b[a])) * FZB_I16_IN;
    }
}

void fzb_delay_chunk(fzb_engine_t *e, uint32_t n)
{
    fzb_delay_t *d = &e->delay;
    uint32_t i;
    float fb = d->fb, a = d->tone_a, lvl = d->level;
    if (!d->len)
        return;
    for (i = 0; i < n; i++) {
        float yl, yr, fl, fr, il, ir;
        d->d += (d->d_to - d->d) * 0.0005f;
        yl = rd(d->l, d->len, d->w, d->d);
        yr = rd(d->r, d->len, d->w, d->d);
        d->tone_l += a * (yl - d->tone_l);
        d->tone_r += a * (yr - d->tone_r);
        fl = d->tone_hp ? yl - d->tone_l : d->tone_l;
        fr = d->tone_hp ? yr - d->tone_r : d->tone_r;
        if (d->pingpong) {
            il = (e->dly_l[i] + e->dly_r[i]) * 0.5f + fb * fr;
            ir = fb * fl;
        } else {
            il = e->dly_l[i] + fb * fl;
            ir = e->dly_r[i] + fb * fr;
        }
        d->l[d->w] = fzb_to_i16(il);
        d->r[d->w] = fzb_to_i16(ir);
        if (++d->w >= d->len)
            d->w = 0;
        e->dry_l[i] += yl * lvl;
        e->dry_r[i] += yr * lvl;
    }
    d->tone_l = fm_flush(d->tone_l);
    d->tone_r = fm_flush(d->tone_r);
}
