/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* The drum voice: four sine operators in one of eight routings, feedback on operator 4, a pitch envelope, a coloured
 * noise source with its own envelope, and an amp envelope over the FM part. One voice per track, monophonic,
 * retriggered with its phases reset; the last output fades out with a 1 ms time constant so a retrigger never clicks.
 *
 * Operators run on 32-bit phase accumulators through a 1,024-point sine table with linear interpolation. Phase
 * modulation is in turns (cycles). Coefficients change at chunk edges (32 frames at most); pitch moves sample by sample
 * between the chunk's two ends, and levels ramp, so nothing zips. */
#include "fzb_dsp.h"

#define FZB_MOD_MAX 2.0f                       /* a modulator at full level moves its target by 2 turns */
#define FZB_FB_MAX 0.4f                        /* feedback at full: 0.4 turns */
#define FZB_TRACK_HEADROOM 0.5f                /* -6 dB a track: eight hits at once leave the limiter little to do */

const uint8_t fzb_algo_mod[FZB_ALGOS][6] = {
    /* 3<-4 2<-3 2<-4 1<-2 1<-3 1<-4 */
    {1, 1, 0, 1, 0, 0},                        /* STACK: 4 > 3 > 2 > 1 */
    {1, 0, 0, 1, 0, 0},                        /* 2 PAIRS: 4 > 3, 2 > 1 */
    {0, 0, 0, 1, 1, 1},                        /* 3 TO 1: 4, 3 and 2 into 1 */
    {1, 0, 0, 1, 1, 0},                        /* BRANCH: 4 > 3 > 1, 2 > 1 */
    {1, 0, 1, 0, 0, 1},                        /* 1 TO 3: 4 into 3, 2 and 1 */
    {0, 0, 0, 0, 0, 0},                        /* ADDITIVE: four carriers */
    {1, 1, 0, 0, 0, 0},                        /* STACK+1: 4 > 3 > 2, and 1 alone */
    {1, 0, 0, 0, 0, 0},                        /* PAIR+2: 4 > 3, and 2 and 1 alone */
};
const uint8_t fzb_algo_car[FZB_ALGOS][FZB_OPS] = {
    {1, 0, 0, 0}, {1, 0, 1, 0}, {1, 0, 0, 0}, {1, 0, 0, 0},
    {1, 1, 1, 0}, {1, 1, 1, 1}, {1, 1, 0, 0}, {1, 1, 1, 0},
};
const char *const fzb_algo_label[FZB_ALGOS] = {
    "STACK", "2 PAIRS", "3 TO 1", "BRANCH", "1 TO 3", "ADDITIVE", "STACK+1", "PAIR+2",
};
static const float CARRIER_GAIN[5] = {0.0f, 1.0f, 0.7f, 0.55f, 0.5f};

static uint8_t clamp_param(int32_t v, uint32_t p)
{
    if (v < (int32_t)fzb_sound_info[p].lo)
        v = fzb_sound_info[p].lo;
    if (v > (int32_t)fzb_sound_info[p].hi)
        v = fzb_sound_info[p].hi;
    return (uint8_t)v;
}

/* the values in force: the kit's, a step's locks over them, then the macros' offsets */
static void voice_values(const fzb_sound_t *s, fzb_voice_t *v)
{
    uint32_t i, m, j;
    for (i = 0; i < FZB_P_COUNT; i++)
        v->eff[i] = v->lock_on[i] ? v->lock_val[i] : s->p[i];
    for (m = 0; m < FZB_MACROS; m++) {
        int32_t d = (int32_t)v->eff[FZB_P_MACRO1 + m] - 64;
        if (d == 0)
            continue;
        for (j = 0; j < FZB_MACRO_TARGETS; j++) {
            uint32_t p = s->macro[m][j].param;
            if (p >= FZB_P_MACRO1)              /* unused slot, or a macro itself: not a target */
                continue;
            v->eff[p] = clamp_param((int32_t)v->eff[p] + d * (int32_t)s->macro[m][j].depth / 64, p);
        }
    }
}

void fzb_voice_prepare(fzb_engine_t *e, int t)
{
    fzb_voice_t *v = &e->voice[t];
    const uint8_t *p = v->eff;
    float fs = e->fs, vel = v->vel, sv, pan;
    uint32_t k, algo, ncar = 0;

    voice_values(&e->sound[t], v);
    algo = p[FZB_P_ALGO] & 7u;
    for (k = 0; k < 6; k++)
        v->mtx[k] = fzb_algo_mod[algo][k] ? FZB_MOD_MAX : 0.0f;
    for (k = 0; k < FZB_OPS; k++)
        ncar += fzb_algo_car[algo][k];
    for (k = 0; k < FZB_OPS; k++)
        v->car[k] = fzb_algo_car[algo][k] ? CARRIER_GAIN[ncar] : 0.0f;
    v->fb_depth = fzb_sq(fzb_u(p[FZB_P_FEEDBACK])) * FZB_FB_MAX;
    v->base_note = (float)p[FZB_P_TUNE] + (float)((int32_t)p[FZB_P_FINE] - 64) * (0.5f / 64.0f);
    v->penv_amt = (float)((int32_t)p[FZB_P_PENV_AMT] - 64);
    v->penv_mul_per_frame_log2 = fzb_fall_log2(fzb_t_decay(p[FZB_P_PENV_DECAY]), fs);
    v->inc_scale = 4294967296.0f / fs;

    for (k = 0; k < FZB_OPS; k++) {
        const uint8_t *o = p + FZB_P_OP(k, 0);
        float fine = fm_exp2f((float)((int32_t)o[FZB_OPF_FINE] - 64) * (1.0f / (64.0f * 12.0f)));
        if (o[FZB_OPF_MODE]) {
            float hz = 20.0f * fm_exp2f(fzb_u(o[FZB_OPF_FREQ]) * 9.64385619f) * fine;   /* 20 Hz .. 16 kHz */
            if (hz > 0.45f * fs)
                hz = 0.45f * fs;
            v->ratio[k] = 0.0f;
            v->fixed_inc[k] = (uint32_t)(hz * v->inc_scale);
        } else {
            v->ratio[k] = fzb_ratio_table[o[FZB_OPF_COARSE] & 31u] * fine;
            v->fixed_inc[k] = 0;
        }
        sv = fzb_u(o[FZB_OPF_VEL]);
        v->op[k].lvl_to = fzb_sq(fzb_u(o[FZB_OPF_LEVEL])) * (1.0f - sv + sv * vel);
        fzb_env_set(&v->op[k].env, fzb_t_attack(o[FZB_OPF_ATTACK]), fzb_t_hold(o[FZB_OPF_HOLD]),
                    fzb_t_decay(o[FZB_OPF_DECAY]), fs);
    }

    v->nlvl = fzb_sq(fzb_u(p[FZB_P_NOISE_LEVEL]));
    if (p[FZB_P_NOISE_COLOUR] < 64u) {
        v->nmode = 0;                           /* low-pass 200 Hz .. 20 kHz */
        fzb_svf_set(&v->nsvf, 200.0f * fm_exp2f((float)p[FZB_P_NOISE_COLOUR] * (6.64385619f / 63.0f)), fs, 1.41421356f);
    } else {
        v->nmode = 1;                           /* high-pass 20 Hz .. 10 kHz */
        fzb_svf_set(&v->nsvf, 20.0f * fm_exp2f((float)(p[FZB_P_NOISE_COLOUR] - 64u) * (8.96578428f / 63.0f)), fs,
                    1.41421356f);
    }
    fzb_env_set(&v->nenv, fzb_t_attack(p[FZB_P_NOISE_ATTACK]), 0.0f, fzb_t_decay(p[FZB_P_NOISE_DECAY]), fs);

    fzb_env_set(&v->aenv, fzb_t_attack(p[FZB_P_AMP_ATTACK]), fzb_t_hold(p[FZB_P_AMP_HOLD]),
                fzb_t_decay(p[FZB_P_AMP_DECAY]), fs);
    sv = fzb_u(p[FZB_P_VEL_SENS]);
    v->alvl = fzb_sq((float)p[FZB_P_VOICE_LEVEL] * 0.01f) * (1.0f - sv + sv * vel * vel);

    fzb_filter_prepare(e, v);

    v->dtype = p[FZB_P_DRIVE_TYPE] & 3u;
    v->dgain = p[FZB_P_DRIVE] ? fm_exp2f(fzb_u(p[FZB_P_DRIVE]) * 5.0f) : 1.0f;
    v->dmakeup = 1.0f;
    v->dstep = 1.0f / (1.0f + fzb_u(p[FZB_P_DRIVE]) * 31.0f);

    pan = fzb_u(p[FZB_P_PAN]) * (0.5f * FM_PI);
    {
        float lvl = fzb_sq((float)p[FZB_P_LEVEL] * 0.01f) * FZB_TRACK_HEADROOM;
        v->gl_to = fm_cosf(pan) * lvl;
        v->gr_to = fm_sinf(pan) * lvl;
        v->gd_to = fzb_sq(fzb_u(p[FZB_P_DELAY_SEND]));         /* sends are post-fader: applied to gl / gr */
        v->gv_to = fzb_sq(fzb_u(p[FZB_P_REVERB_SEND]));
    }
    v->gen = e->gen[t];
}

void fzb_voice_start(fzb_engine_t *e, int t, const fzb_event_t *ev)
{
    fzb_voice_t *v = &e->voice[t];
    uint32_t k;
    int was = v->active || v->tail;

    for (k = 0; k < FZB_P_COUNT; k++)
        v->lock_on[k] = 0;
    for (k = 0; k < ev->nlocks; k++)
        if (ev->locks[k].param < FZB_P_COUNT) {
            v->lock_on[ev->locks[k].param] = 1;
            v->lock_val[ev->locks[k].param] = clamp_param(ev->locks[k].value, ev->locks[k].param);
        }
    v->vel = ev->vel;
    v->declick = v->last_out;                   /* where the old sound was: faded out, not cut */
    v->declick_mul = fm_exp2f(-1.44269504f / (0.001f * e->fs));   /* time constant 1 ms */
    fzb_voice_prepare(e, t);

    for (k = 0; k < FZB_OPS; k++) {
        v->op[k].phase = 0;
        v->op[k].lvl = v->op[k].lvl_to;
        fzb_env_trigger(&v->op[k].env);
    }
    v->fb1 = v->fb2 = 0.0f;
    v->penv = 1.0f;
    v->fenv = 1.0f;
    fzb_env_trigger(&v->nenv);
    fzb_env_trigger(&v->aenv);
    if (!was) {
        v->gl = v->gl_to;
        v->gr = v->gr_to;
        v->gd = v->gd_to;
        v->gv = v->gv_to;
    }
    v->active = 1;
    v->tail = 0;
}

uint32_t fzb_voice_render(fzb_engine_t *e, int t, float *out, uint32_t n)
{
    fzb_voice_t *v = &e->voice[t];
    uint32_t i, k;
    float declick = v->declick, dmul = v->declick_mul;

    if (v->gen != e->gen[t])
        fzb_voice_prepare(e, t);

    if (v->aenv.stage != FZB_ENV_OFF) {
        uint32_t ph[FZB_OPS], inc[FZB_OPS];
        int32_t dinc[FZB_OPS];
        float lvl[FZB_OPS], dl[FZB_OPS];
        float penv1 = v->penv * fm_exp2f(v->penv_mul_per_frame_log2 * (float)n);
        float hz0 = fzb_note_hz(v->base_note + v->penv_amt * v->penv);
        float hz1 = fzb_note_hz(v->base_note + v->penv_amt * penv1);
        float lim = 0.45f * e->fs, inv_n = 1.0f / (float)n;
        float m34 = v->mtx[0], m23 = v->mtx[1], m24 = v->mtx[2], m12 = v->mtx[3], m13 = v->mtx[4], m14 = v->mtx[5];
        float c1 = v->car[0], c2 = v->car[1], c3 = v->car[2], c4 = v->car[3];
        float fbd = v->fb_depth * 0.5f, fb1 = v->fb1, fb2 = v->fb2, alvl = v->alvl;

        v->penv = penv1 < 1.0e-6f ? 0.0f : penv1;
        for (k = 0; k < FZB_OPS; k++) {
            if (v->ratio[k] > 0.0f) {
                float f0 = hz0 * v->ratio[k], f1 = hz1 * v->ratio[k];
                uint32_t i0, i1;
                if (f0 > lim)
                    f0 = lim;
                if (f1 > lim)
                    f1 = lim;
                i0 = (uint32_t)(f0 * v->inc_scale);
                i1 = (uint32_t)(f1 * v->inc_scale);
                inc[k] = i0;
                dinc[k] = ((int32_t)i1 - (int32_t)i0) / (int32_t)n;
            } else {
                inc[k] = v->fixed_inc[k];
                dinc[k] = 0;
            }
            ph[k] = v->op[k].phase;
            lvl[k] = v->op[k].lvl;
            dl[k] = (v->op[k].lvl_to - lvl[k]) * inv_n;
        }

        /* one operator at a time across the chunk, modulators first: each loop but operator 4's (feedback) has no
         * chain from one frame to the next, which suits an in-order core. The same sums in the same order as frame
         * by frame, so the output is identical. An operator at level 0 only keeps its envelope's time. */
        {
            float b1[FZB_CHUNK], b2[FZB_CHUNK], b3[FZB_CHUNK], b4[FZB_CHUNK];
            fzb_env_t *en;
#define FZB_SILENT(k) (lvl[k] == 0.0f && dl[k] == 0.0f)
#define FZB_IDLE(k, b)                                                                                            \
    do {                                                                                                          \
        for (i = 0; i < n; i++) {                                                                                 \
            (void)fzb_env_step(en);                                                                               \
            b[i] = 0.0f;                                                                                          \
        }                                                                                                         \
        ph[k] += inc[k] * n + (uint32_t)dinc[k] * (n * (n - 1u) / 2u);   /* the frames' increments summed, mod 2^32 */ \
        inc[k] += (uint32_t)dinc[k] * n;                                                                          \
    } while (0)
            en = &v->op[3].env;
            if (FZB_SILENT(3) && fbd == 0.0f) {
                FZB_IDLE(3, b4);
            } else {
                for (i = 0; i < n; i++) {
                    float o4 = fzb_sin(ph[3] + fzb_turns(fbd * (fb1 + fb2))) * fzb_env_step(en) * lvl[3];
                    fb2 = fb1;
                    fb1 = o4;
                    b4[i] = o4;
                    ph[3] += inc[3];
                    inc[3] = (uint32_t)((int32_t)inc[3] + dinc[3]);
                    lvl[3] += dl[3];
                }
            }
            en = &v->op[2].env;
            if (FZB_SILENT(2)) {
                FZB_IDLE(2, b3);
            } else {
                for (i = 0; i < n; i++) {
                    b3[i] = fzb_sin(ph[2] + fzb_turns(m34 * b4[i])) * fzb_env_step(en) * lvl[2];
                    ph[2] += inc[2];
                    inc[2] = (uint32_t)((int32_t)inc[2] + dinc[2]);
                    lvl[2] += dl[2];
                }
            }
            en = &v->op[1].env;
            if (FZB_SILENT(1)) {
                FZB_IDLE(1, b2);
            } else {
                for (i = 0; i < n; i++) {
                    b2[i] = fzb_sin(ph[1] + fzb_turns(m23 * b3[i] + m24 * b4[i])) * fzb_env_step(en) * lvl[1];
                    ph[1] += inc[1];
                    inc[1] = (uint32_t)((int32_t)inc[1] + dinc[1]);
                    lvl[1] += dl[1];
                }
            }
            en = &v->op[0].env;
            if (FZB_SILENT(0)) {
                FZB_IDLE(0, b1);
            } else {
                for (i = 0; i < n; i++) {
                    b1[i] = fzb_sin(ph[0] + fzb_turns(m12 * b2[i] + m13 * b3[i] + m14 * b4[i])) * fzb_env_step(en) *
                            lvl[0];
                    ph[0] += inc[0];
                    inc[0] = (uint32_t)((int32_t)inc[0] + dinc[0]);
                    lvl[0] += dl[0];
                }
            }
#undef FZB_IDLE
#undef FZB_SILENT
            for (i = 0; i < n; i++)
                out[i] = (c1 * b1[i] + c2 * b2[i] + c3 * b3[i] + c4 * b4[i]) * fzb_env_step(&v->aenv) * alvl;
        }
        for (k = 0; k < FZB_OPS; k++) {
            v->op[k].phase = ph[k];
            v->op[k].lvl = v->op[k].lvl_to;
            fzb_env_chunk_end(&v->op[k].env);
        }
        v->fb1 = fm_flush(fb1);
        v->fb2 = fm_flush(fb2);
        fzb_env_chunk_end(&v->aenv);
    } else {
        for (i = 0; i < n; i++)
            out[i] = 0.0f;
    }

    if (v->nlvl > 0.0f && v->nenv.stage != FZB_ENV_OFF) {
        float g = v->nlvl * v->alvl, k2 = v->nsvf.k;
        for (i = 0; i < n; i++) {
            float x = fzb_noise(&e->rng), lp, bp, y;
            fzb_svf_tick(&v->nsvf, x, &lp, &bp);
            y = v->nmode ? x - k2 * bp - lp : lp;
            out[i] += y * fzb_env_step(&v->nenv) * g;
        }
        fzb_svf_flush(&v->nsvf);
        fzb_env_chunk_end(&v->nenv);
    } else if (v->nenv.stage != FZB_ENV_OFF) {
        for (i = 0; i < n; i++)
            (void)fzb_env_step(&v->nenv);       /* silent, but keeps its time */
        fzb_env_chunk_end(&v->nenv);
    }

    if (declick != 0.0f) {
        for (i = 0; i < n; i++) {
            out[i] += declick;
            declick *= dmul;
        }
        v->declick = fm_fabsf(declick) < 1.0e-6f ? 0.0f : declick;
    }
    v->last_out = out[n - 1u];
    v->active = (uint8_t)(v->aenv.stage != FZB_ENV_OFF || v->nenv.stage != FZB_ENV_OFF || v->declick != 0.0f);
    return v->active;
}
