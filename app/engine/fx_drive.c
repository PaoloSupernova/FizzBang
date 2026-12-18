/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* Each track's drive, after its filter: soft clip, hard clip, wavefold or decimate. DRIVE 0 passes the sound as it is. */
#include "fzb_dsp.h"

static inline float soft(float y)              /* a rational tanh: smooth, reaches +-1 at +-3 */
{
    if (y > 3.0f)
        return 1.0f;
    if (y < -3.0f)
        return -1.0f;
    return y * (27.0f + y * y) / (27.0f + 9.0f * y * y);
}

static inline float fold(float y)              /* triangle folding: whatever passes +-1 turns back */
{
    float t = (y + 1.0f) * 0.25f;
    t -= fm_floorf(t);
    return 4.0f * fm_fabsf(t - 0.5f) - 1.0f;
}

void fzb_drive_chunk(fzb_voice_t *v, float *x, uint32_t n)
{
    uint32_t i;
    float g = v->dgain;
    if (v->eff[FZB_P_DRIVE] == 0u)
        return;
    switch (v->dtype) {
    case 0:
        for (i = 0; i < n; i++)
            x[i] = soft(x[i] * g);
        break;
    case 1:
        for (i = 0; i < n; i++)
            x[i] = fm_clampf(x[i] * g, -1.0f, 1.0f);
        break;
    case 2:
        for (i = 0; i < n; i++)
            x[i] = fold(x[i] * g);
        break;
    default:                                    /* decimate: a sample held for 1 .. 32 frames */
        for (i = 0; i < n; i++) {
            v->dphase += v->dstep;
            if (v->dphase >= 1.0f) {
                v->dphase -= 1.0f;
                v->dhold = x[i];
            }
            x[i] = v->dhold;
        }
        break;
    }
}
