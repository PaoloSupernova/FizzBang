/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* The sine table and the envelopes. */
#include "fzb_dsp.h"

float fzb_sin_tab[FZB_SIN_N + 1u];

void fzb_tables_init(void)
{
    uint32_t i;
    for (i = 0; i <= FZB_SIN_N; i++)
        fzb_sin_tab[i] = fm_sinf((float)i * (FM_TWO_PI / (float)FZB_SIN_N));
    fzb_sin_tab[FZB_SIN_N] = fzb_sin_tab[0];
}

static void env_enter_decay(fzb_env_t *e)
{
    e->stage = FZB_ENV_DECAY;
    e->mul = e->dec_mul;
    e->add = 0.0f;
    e->left = FZB_FOREVER;
}

static void env_enter_hold(fzb_env_t *e)
{
    e->v = 1.0f;
    if (e->hold_n) {
        e->stage = FZB_ENV_HOLD;
        e->mul = 1.0f;
        e->add = 0.0f;
        e->left = e->hold_n;
    } else {
        env_enter_decay(e);
    }
}

void fzb_env_set(fzb_env_t *e, float attack_s, float hold_s, float decay_s, float fs)
{
    e->att_n = (uint32_t)(attack_s * fs + 0.5f);
    e->att_inc = e->att_n ? 1.0f / (float)e->att_n : 0.0f;
    e->hold_n = (uint32_t)(hold_s * fs + 0.5f);
    e->dec_mul = fm_exp2f(fzb_fall_log2(decay_s, fs));
    if (e->choked)
        return;                         /* a choke's fade keeps its own rate */
    if (e->stage == FZB_ENV_ATTACK) {
        if (e->att_n) {
            float rest = (1.0f - e->v) * (float)e->att_n;
            e->add = e->att_inc;
            e->left = rest < 1.0f ? 1u : (uint32_t)rest;
        } else {
            env_enter_hold(e);
        }
    } else if (e->stage == FZB_ENV_DECAY) {
        e->mul = e->dec_mul;
    }
}

void fzb_env_trigger(fzb_env_t *e)
{
    e->choked = 0;
    if (e->att_n) {
        e->stage = FZB_ENV_ATTACK;
        e->v = 0.0f;
        e->mul = 1.0f;
        e->add = e->att_inc;
        e->left = e->att_n;
    } else {
        env_enter_hold(e);
    }
}

void fzb_env_next(fzb_env_t *e)
{
    switch (e->stage) {
    case FZB_ENV_ATTACK:
        env_enter_hold(e);
        break;
    case FZB_ENV_HOLD:
        env_enter_decay(e);
        break;
    default:
        e->left = FZB_FOREVER;
        break;
    }
}

void fzb_env_chunk_end(fzb_env_t *e)
{
    if (e->stage == FZB_ENV_DECAY && e->v < FZB_ENV_FLOOR) {
        e->stage = FZB_ENV_OFF;
        e->v = 0.0f;
        e->mul = 0.0f;
        e->add = 0.0f;
        e->left = FZB_FOREVER;
        e->choked = 0;
    }
}

void fzb_env_choke(fzb_env_t *e, float fs)
{
    if (e->stage == FZB_ENV_OFF)
        return;
    e->choked = 1;
    e->stage = FZB_ENV_DECAY;
    e->mul = fm_exp2f(fzb_fall_log2(0.004f, fs));
    e->add = 0.0f;
    e->left = FZB_FOREVER;
}
