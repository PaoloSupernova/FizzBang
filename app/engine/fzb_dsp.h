/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* The engine's own helpers: the sine table, the noise source, the parameter curves, envelopes and the state-variable
 * filter. Internal to app/engine. All maths goes through fm1-base's fastmath.h. */
#ifndef FZB_DSP_H
#define FZB_DSP_H
#include "fzb_engine.h"
#include "fastmath.h"

#define FZB_SIN_BITS 10u
#define FZB_SIN_N (1u << FZB_SIN_BITS)
extern float fzb_sin_tab[FZB_SIN_N + 1u];      /* one cycle and a guard point, filled by fzb_tables_init */
void fzb_tables_init(void);

#define FZB_ENV_FLOOR 1.0e-4f                  /* -80 dB: an envelope below it is done */
#define FZB_LOG2_1000 9.96578428f              /* -60 dB in log2 units */
enum { FZB_ENV_OFF, FZB_ENV_ATTACK, FZB_ENV_HOLD, FZB_ENV_DECAY };
#define FZB_FOREVER 0xFFFFFFFFu

/* sine of a 32-bit phase (2^32 = one cycle), linear interpolation in the table */
static inline float fzb_sin(uint32_t ph)
{
    uint32_t i = ph >> (32u - FZB_SIN_BITS);
    float f = (float)(ph & ((1u << (32u - FZB_SIN_BITS)) - 1u)) * (1.0f / (float)(1u << (32u - FZB_SIN_BITS)));
    float a = fzb_sin_tab[i];
    return a + f * (fzb_sin_tab[i + 1u] - a);
}

/* turns (cycles, +-64 at most) to a phase offset, modulo one cycle */
static inline uint32_t fzb_turns(float x)
{
    return (uint32_t)(int32_t)(x * 16777216.0f) << 8;
}

/* xorshift32: the one random source, seeded, so renders repeat */
static inline uint32_t fzb_rng(uint32_t *s)
{
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}
static inline float fzb_noise(uint32_t *s)    /* -1 .. 1 */
{
    return (float)(int32_t)fzb_rng(s) * (1.0f / 2147483648.0f);
}

static inline float fzb_u(uint8_t v) { return (float)v * (1.0f / 127.0f); }          /* 0..127 to 0..1 */
static inline float fzb_sq(float x) { return x * x; }

/* times from a 0..127 value, in seconds */
static inline float fzb_t_decay(uint8_t v) { return 0.001f * fm_exp2f((float)v * (1.0f / 11.0f)); }   /* 1 ms .. 3 s */
static inline float fzb_t_attack(uint8_t v) { return v ? 0.0001f * fm_exp2f((float)v * (1.0f / 11.0f)) : 0.0f; }
static inline float fzb_t_hold(uint8_t v) { return v ? 0.001f * fm_exp2f((float)v * (1.0f / 11.0f)) : 0.0f; }

/* log2 of the per-frame factor that falls 60 dB in t seconds */
static inline float fzb_fall_log2(float t, float fs) { return -FZB_LOG2_1000 / (t * fs); }

static inline float fzb_note_hz(float note) { return 440.0f * fm_exp2f((note - 69.0f) * (1.0f / 12.0f)); }

/* envelopes: attack (linear), hold, decay (exponential, by multiplication) */
void fzb_env_set(fzb_env_t *e, float attack_s, float hold_s, float decay_s, float fs);   /* times; keeps the stage */
void fzb_env_trigger(fzb_env_t *e);
void fzb_env_next(fzb_env_t *e);
static inline float fzb_env_step(fzb_env_t *e)
{
    float v = e->v;
    e->v = v * e->mul + e->add;
    if (--e->left == 0u)
        fzb_env_next(e);
    return v;
}
void fzb_env_chunk_end(fzb_env_t *e);         /* a decay below the floor ends */
void fzb_env_choke(fzb_env_t *e, float fs);   /* a fast fade from where it is: about 5 ms to the floor */

/* state-variable filter (topology-preserving): coefficients for a cutoff in Hz and a damping k (2 = no resonance) */
static inline void fzb_svf_set(fzb_svf_t *f, float hz, float fs, float k)
{
    float g;
    if (hz > 0.45f * fs)
        hz = 0.45f * fs;
    if (hz < 10.0f)
        hz = 10.0f;
    g = fm_tanf(FM_PI * hz / fs);
    f->k = k;
    f->a1 = 1.0f / (1.0f + g * (g + k));
    f->a2 = g * f->a1;
    f->a3 = g * f->a2;
}
/* one sample: low-pass in *lp, band-pass in *bp; high-pass is x - k * bp - lp */
static inline void fzb_svf_tick(fzb_svf_t *f, float x, float *lp, float *bp)
{
    float v3 = x - f->ic2;
    float v1 = f->a1 * f->ic1 + f->a2 * v3;
    float v2 = f->ic2 + f->a2 * f->ic1 + f->a3 * v3;
    f->ic1 = 2.0f * v1 - f->ic1;
    f->ic2 = 2.0f * v2 - f->ic2;
    *lp = v2;
    *bp = v1;
}
static inline void fzb_svf_flush(fzb_svf_t *f)
{
    f->ic1 = fm_flush(f->ic1);
    f->ic2 = fm_flush(f->ic2);
}

static inline int16_t fzb_to_i16(float x)     /* +-2.0 full scale in the delay and reverb lines: 6 dB headroom */
{
    float y = x * 16384.0f;
    if (y > 32767.0f)
        y = 32767.0f;
    if (y < -32768.0f)
        y = -32768.0f;
    return (int16_t)(int32_t)y;
}
#define FZB_I16_IN (1.0f / 16384.0f)

/* the voice and the effects, each a chunk at a time (engine.c calls them) */
void fzb_voice_prepare(fzb_engine_t *e, int t);                      /* the values in force, then the coefficients */
void fzb_voice_start(fzb_engine_t *e, int t, const fzb_event_t *ev);
uint32_t fzb_voice_render(fzb_engine_t *e, int t, float *out, uint32_t n);   /* 1 = still sounding */
void fzb_filter_prepare(fzb_engine_t *e, fzb_voice_t *v);
int fzb_filter_chunk(fzb_engine_t *e, fzb_voice_t *v, float *x, uint32_t n);  /* 1 = output above -100 dB */
void fzb_drive_chunk(fzb_voice_t *v, float *x, uint32_t n);
void fzb_delay_prepare(fzb_engine_t *e);
void fzb_delay_chunk(fzb_engine_t *e, uint32_t n);
void fzb_reverb_prepare(fzb_engine_t *e);
void fzb_reverb_chunk(fzb_engine_t *e, uint32_t n);
void fzb_crush_prepare(fzb_engine_t *e);
void fzb_crush_chunk(fzb_engine_t *e, uint32_t n);
void fzb_comp_prepare(fzb_engine_t *e);
void fzb_comp_chunk(fzb_engine_t *e, uint32_t n);
void fzb_limiter_init(fzb_limiter_t *l, float fs);
void fzb_limiter_chunk(fzb_engine_t *e, float *lr, uint32_t n);

#endif
