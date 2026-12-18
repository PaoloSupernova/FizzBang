/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* The master bitcrush: sample-rate reduction (a held sample, fractional rates), bit depth (2 .. 16 bits) and a mix. */
#include "fzb_dsp.h"

void fzb_crush_prepare(fzb_engine_t *e)
{
    fzb_crush_t *c = &e->crush;
    const uint8_t *m = e->master.p;
    float bits = 16.0f - fzb_u(m[FZB_M_CRUSH_BITS]) * 14.0f;
    c->step = 1.0f / (1.0f + fzb_sq(fzb_u(m[FZB_M_CRUSH_RATE])) * 63.0f);
    c->q = fm_exp2f(bits - 1.0f);
    c->inv_q = 1.0f / c->q;
    c->mix = fzb_u(m[FZB_M_CRUSH_MIX]);
    c->on = (uint8_t)(m[FZB_M_CRUSH_MIX] && (m[FZB_M_CRUSH_RATE] || m[FZB_M_CRUSH_BITS]));
}

void fzb_crush_chunk(fzb_engine_t *e, uint32_t n)
{
    fzb_crush_t *c = &e->crush;
    uint32_t i;
    float mix = c->mix, dry = 1.0f - c->mix;
    if (!c->on)
        return;
    for (i = 0; i < n; i++) {
        c->ph += c->step;
        if (c->ph >= 1.0f) {
            c->ph -= 1.0f;
            c->hold_l = fm_floorf(e->dry_l[i] * c->q + 0.5f) * c->inv_q;
            c->hold_r = fm_floorf(e->dry_r[i] * c->q + 0.5f) * c->inv_q;
        }
        e->dry_l[i] = e->dry_l[i] * dry + c->hold_l * mix;
        e->dry_r[i] = e->dry_r[i] * dry + c->hold_r * mix;
    }
}
