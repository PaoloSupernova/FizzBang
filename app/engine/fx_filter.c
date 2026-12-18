/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* Each track's multimode filter: a state-variable filter (low-pass, high-pass or band-pass) with resonance and its
 * own decaying envelope on the cutoff. Coefficients change at chunk edges. */
#include "fzb_dsp.h"

#define LOG2_20HZ 4.32192809f

void fzb_filter_prepare(fzb_engine_t *e, fzb_voice_t *v)
{
    const uint8_t *p = v->eff;
    v->ftype = p[FZB_P_FILTER_TYPE] & 3u;
    v->fcut_oct = LOG2_20HZ + fzb_u(p[FZB_P_CUTOFF]) * FZB_LOG2_1000;          /* 20 Hz .. 20 kHz */
    v->fsvf.k = 2.0f * fm_exp2f(-fzb_u(p[FZB_P_RESO]) * 5.32192809f);          /* 2 (flat) .. 0.05 */
    v->fenv_amt_oct = (float)((int32_t)p[FZB_P_FENV_AMT] - 64) * (8.0f / 63.0f);
    v->fenv_mul_log2 = fzb_fall_log2(fzb_t_decay(p[FZB_P_FENV_DECAY]), e->fs);
}

int fzb_filter_chunk(fzb_engine_t *e, fzb_voice_t *v, float *x, uint32_t n)
{
    uint32_t i;
    float peak = 0.0f, k, oct;
    if (v->ftype == 0u) {
        for (i = 0; i < n; i++)
            if (fm_fabsf(x[i]) > peak)
                peak = fm_fabsf(x[i]);
        return peak > 1.0e-5f;
    }
    oct = v->fcut_oct + v->fenv_amt_oct * v->fenv;
    if (oct > 15.0f)
        oct = 15.0f;
    k = v->fsvf.k;
    fzb_svf_set(&v->fsvf, fm_exp2f(oct), e->fs, k);
    v->fenv *= fm_exp2f(v->fenv_mul_log2 * (float)n);
    if (v->fenv < 1.0e-6f)
        v->fenv = 0.0f;
    for (i = 0; i < n; i++) {
        float lp, bp, y;
        fzb_svf_tick(&v->fsvf, x[i], &lp, &bp);
        y = v->ftype == 1u ? lp : v->ftype == 2u ? x[i] - k * bp - lp : bp;
        x[i] = y;
        if (fm_fabsf(y) > peak)
            peak = fm_fabsf(y);
    }
    fzb_svf_flush(&v->fsvf);
    return peak > 1.0e-5f || fm_fabsf(v->fsvf.ic1) > 1.0e-5f || fm_fabsf(v->fsvf.ic2) > 1.0e-5f;
}
