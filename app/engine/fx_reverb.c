/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* The master reverb: a pre-delay, two allpass diffusers and an eight-line feedback delay network with a Hadamard
 * mix and a damping low-pass in each line. SIZE sets the decay time (0.2 s .. 8 s); the line lengths stay fixed, so a
 * change of size never glitches. Lines are int16 with 6 dB of headroom. */
#include "fzb_dsp.h"

void fzb_reverb_prepare(fzb_engine_t *e)
{
    fzb_reverb_t *r = &e->reverb;
    const uint8_t *m = e->master.p;
    float rt60 = 0.2f * fm_exp2f(fzb_u(m[FZB_M_REV_SIZE]) * 5.32192809f);
    float fc = 20000.0f * fm_exp2f(-fzb_u(m[FZB_M_REV_DAMP]) * 4.32192809f);    /* 20 kHz .. 1 kHz */
    uint32_t k;
    for (k = 0; k < FZB_REV_LINES; k++)
        r->g[k] = fm_exp2f(-FZB_LOG2_1000 * (float)r->len[k] / (e->fs * rt60));
    r->lp_a = 1.0f - fm_expf(-FM_TWO_PI * fc / e->fs);
    r->pre_d = (uint32_t)(fzb_u(m[FZB_M_REV_PREDELAY]) * 0.1f * e->fs);
    if (r->pre_d >= r->pre_len)
        r->pre_d = r->pre_len - 1u;
    r->level = fzb_sq(fzb_u(m[FZB_M_REV_LEVEL]) * 1.27f) * 0.5f;
}

static inline float allpass(int16_t *b, uint32_t len, uint32_t *w, float x)
{
    float d = (float)b[*w] * FZB_I16_IN, y = d - 0.6f * x;
    b[*w] = fzb_to_i16(x + 0.6f * y);
    if (++*w >= len)
        *w = 0;
    return y;
}

void fzb_reverb_chunk(fzb_engine_t *e, uint32_t n)
{
    fzb_reverb_t *r = &e->reverb;
    uint32_t i, k;
    float a = r->lp_a, lvl = r->level;
    if (!r->pre_len)
        return;
    for (i = 0; i < n; i++) {
        float x, y[FZB_REV_LINES], h[FZB_REV_LINES], ol, orr;
        uint32_t rp;
        /* pre-delay */
        r->pre[r->pre_w] = fzb_to_i16(e->rev[i]);
        rp = r->pre_w >= r->pre_d ? r->pre_w - r->pre_d : r->pre_w + r->pre_len - r->pre_d;
        x = (float)r->pre[rp] * FZB_I16_IN;
        if (++r->pre_w >= r->pre_len)
            r->pre_w = 0;
        x = allpass(r->ap[0], r->ap_len[0], &r->ap_w[0], x);
        x = allpass(r->ap[1], r->ap_len[1], &r->ap_w[1], x);
        /* the lines' outputs, damped */
        for (k = 0; k < FZB_REV_LINES; k++) {
            float s = (float)r->line[k][r->w[k]] * FZB_I16_IN;
            r->damp[k] += a * (s - r->damp[k]);
            y[k] = r->damp[k] * r->g[k];
        }
        ol = y[0] - y[2] + y[4] - y[6];
        orr = y[1] - y[3] + y[5] - y[7];
        /* Hadamard 8, scaled by 1/sqrt(8) */
        for (k = 0; k < 8; k += 2) {
            float p = y[k], q = y[k + 1];
            h[k] = p + q;
            h[k + 1] = p - q;
        }
        for (k = 0; k < 8; k += 4) {
            float p0 = h[k], p1 = h[k + 1], q0 = h[k + 2], q1 = h[k + 3];
            h[k] = p0 + q0;
            h[k + 1] = p1 + q1;
            h[k + 2] = p0 - q0;
            h[k + 3] = p1 - q1;
        }
        for (k = 0; k < 4; k++) {
            float p = h[k], q = h[k + 4];
            h[k] = p + q;
            h[k + 4] = p - q;
        }
        for (k = 0; k < FZB_REV_LINES; k++) {
            float in = (k & 1u) ? -x : x;
            r->line[k][r->w[k]] = fzb_to_i16(h[k] * 0.35355339f + in * 0.5f);
            if (++r->w[k] >= r->len[k])
                r->w[k] = 0;
        }
        e->dry_l[i] += ol * lvl;
        e->dry_r[i] += orr * lvl;
    }
    for (k = 0; k < FZB_REV_LINES; k++)
        r->damp[k] = fm_flush(r->damp[k]);
}
