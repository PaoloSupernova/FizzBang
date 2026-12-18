/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* The master compressor: one AMOUNT control sets threshold (0 .. -30 dB) and ratio (1:1 .. 6:1) together, plus attack,
 * release and makeup. A peak detector, stereo-linked, runs each frame; the gain is worked out each 8 frames and
 * ramps between. Its gain reduction is kept for the screen's meter. */
#include "fzb_dsp.h"

#define COMP_STEP 8u

void fzb_comp_prepare(fzb_engine_t *e)
{
    fzb_comp_t *c = &e->comp;
    const uint8_t *m = e->master.p;
    float amt = fzb_u(m[FZB_M_COMP_AMOUNT]);
    float ta = 0.0001f * fm_exp2f(fzb_u(m[FZB_M_COMP_ATTACK]) * 8.22881869f);   /* 0.1 .. 30 ms */
    float tr = 0.02f * fm_exp2f(fzb_u(m[FZB_M_COMP_RELEASE]) * 5.64385619f);    /* 20 ms .. 1 s */
    c->on = m[FZB_M_COMP_AMOUNT] != 0u;
    c->thr_db = -30.0f * amt;
    c->slope = 1.0f - 1.0f / (1.0f + 5.0f * amt);
    c->att = 1.0f - fm_expf(-1.0f / (ta * e->fs));
    c->rel = 1.0f - fm_expf(-1.0f / (tr * e->fs));
    c->makeup = fm_db2lin(fzb_u(m[FZB_M_COMP_MAKEUP]) * 18.0f);
    if (!c->on) {
        c->gain = c->gain_to = 1.0f;
        c->gain_step = 0.0f;
        c->env = 0.0f;
    }
}

void fzb_comp_chunk(fzb_engine_t *e, uint32_t n)
{
    fzb_comp_t *c = &e->comp;
    uint32_t i;
    if (!c->on)
        return;
    for (i = 0; i < n; i++) {
        float x = fm_maxf(fm_fabsf(e->dry_l[i]), fm_fabsf(e->dry_r[i]));
        c->env += (x > c->env ? c->att : c->rel) * (x - c->env);
        if (c->n == 0u) {
            float over = c->env > 1.0e-6f ? 6.02059991f * fm_log2f(c->env) - c->thr_db : -100.0f;
            float gr = over > 0.0f ? -over * c->slope : 0.0f;
            if (gr < c->gr_db)
                c->gr_db = gr;
            c->gain_to = fm_db2lin(gr) * c->makeup;
            c->gain_step = (c->gain_to - c->gain) * (1.0f / (float)COMP_STEP);
            c->n = COMP_STEP;
        }
        c->n--;
        c->gain += c->gain_step;
        e->dry_l[i] *= c->gain;
        e->dry_r[i] *= c->gain;
    }
    c->env = fm_flush(c->env);
}
