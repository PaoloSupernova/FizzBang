/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* The output limiter, always on and not on any page: it keeps the mix under -0.5 dBFS to protect ears and the
 * speaker. It looks 32 frames (0.7 ms) ahead: the gain it needs for each frame is the least over that window, held
 * and released smoothly, then averaged over the window, so the gain has fully come down by the time a peak arrives.
 * A clamp after it catches anything left. */
#include "fzb_dsp.h"

#define LA FZB_LIM_LA

void fzb_limiter_init(fzb_limiter_t *l, float fs)
{
    uint32_t i;
    for (i = 0; i < LA; i++) {
        l->dl[i] = l->dr[i] = 0.0f;
        l->box[i] = 1.0f;
    }
    for (i = 0; i <= LA; i++)
        l->gmin[i] = 1.0f;
    l->box_sum = (float)LA;
    l->h = 1.0f;
    l->i = 0;
    l->ceiling = 0.94406088f;                   /* -0.5 dBFS */
    l->rel = 1.0f - fm_expf(-1.0f / (0.05f * fs));   /* 50 ms back up */
}

void fzb_limiter_chunk(fzb_engine_t *e, float *lr, uint32_t n)
{
    fzb_limiter_t *l = &e->lim;
    uint32_t i, j;
    float sum = 0.0f;
    for (j = 0; j < LA; j++)
        sum += l->box[j];                       /* fresh each chunk: no drift */
    l->box_sum = sum;
    for (i = 0; i < n; i++) {
        float xl = e->dry_l[i], xr = e->dry_r[i];
        float pk = fm_maxf(fm_fabsf(xl), fm_fabsf(xr));
        float r = pk > l->ceiling ? l->ceiling / pk : 1.0f, gm = r, g, ol, orr;
        uint32_t slot = l->i;
        l->gmin[slot % (LA + 1u)] = r;
        for (j = 0; j <= LA; j++)
            gm = fm_minf(gm, l->gmin[j]);
        l->h = fm_minf(gm, l->h + (1.0f - l->h) * l->rel);
        l->box_sum += l->h - l->box[slot % LA];
        l->box[slot % LA] = l->h;
        g = l->box_sum * (1.0f / (float)LA);
        ol = l->dl[slot % LA] * g;
        orr = l->dr[slot % LA] * g;
        l->dl[slot % LA] = xl;
        l->dr[slot % LA] = xr;
        l->i = (slot + 1u) % (LA * (LA + 1u));
        lr[2u * i] = fm_clampf(ol, -1.0f, 1.0f);
        lr[2u * i + 1u] = fm_clampf(orr, -1.0f, 1.0f);
    }
}
