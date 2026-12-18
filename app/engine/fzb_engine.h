/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* FizzBang's sound engine: eight monophonic FM drum voices, each with its own filter, drive, pan, level and sends,
 * into a master chain (delay and reverb returns, bitcrush, compressor, limiter).
 *
 * Pure C99. No platform calls, no allocation: the caller owns the engine struct and lends one block of memory for the
 * delay and reverb lines. Single-precision floats only, with fm1-base's fastmath.h as the one maths library, so a
 * build with -ffp-contract=off gives the same samples on the FM-1, the host and in WebAssembly.
 *
 * Use:
 *   fzb_engine_init(e, fs, mem, mem_bytes)     once; fzb_engine_mem_bytes(fs) says how much memory to lend
 *   e->sound[t] / e->master                     the live kit and master settings: edit them from one context, then
 *                                               fzb_sound_changed(e, t) or fzb_master_changed(e)
 *   fzb_trigger(e, t, vel, locks, n, offset)    a hit on track t, `offset` frames into the next render
 *   fzb_render(e, lr, frames)                   stereo float out, interleaved, full scale +-1
 */
#ifndef FZB_ENGINE_H
#define FZB_ENGINE_H
#include <stdint.h>

#define FZB_TRACKS 8
#define FZB_OPS 4
#define FZB_ALGOS 8
#define FZB_MACROS 4
#define FZB_MACRO_TARGETS 4
#define FZB_CHUNK 32u              /* control rate: coefficients and envelopes' stages each 32 frames at most */
#define FZB_MAX_EVENTS 64u         /* triggers queued for one render */
#define FZB_STEP_LOCKS 16u         /* step locks a single hit carries */
#define FZB_DELAY_MAX_S 1.0f       /* longest delay, each side (docs/RAM_FLASH_BUDGET.md) */

/* ------------------------------------------------------------------------------------------- sound parameters --- */
/* One byte each, 0..127 unless the table in fzb_params.c says otherwise. Step locks and macros address them by id. */
enum {
    FZB_OPF_MODE,                  /* 0 ratio, 1 fixed frequency */
    FZB_OPF_COARSE,                /* ratio: index into the ratio table, 0..31 */
    FZB_OPF_FREQ,                  /* fixed: 20 Hz .. 16 kHz */
    FZB_OPF_FINE,                  /* 64 = 0, +-1 semitone */
    FZB_OPF_LEVEL,
    FZB_OPF_ATTACK,
    FZB_OPF_HOLD,
    FZB_OPF_DECAY,
    FZB_OPF_VEL,                   /* velocity sensitivity */
    FZB_OPF_COUNT
};

enum {
    FZB_P_ALGO,                    /* 0..7 */
    FZB_P_FEEDBACK,                /* on operator 4 */
    FZB_P_TUNE,                    /* base pitch as a MIDI note number */
    FZB_P_FINE,                    /* 64 = 0, +-50 cents */
    FZB_P_PENV_AMT,                /* pitch envelope, 64 = 0, +-63 semitones */
    FZB_P_PENV_DECAY,
    FZB_P_AMP_ATTACK,
    FZB_P_AMP_HOLD,
    FZB_P_AMP_DECAY,
    FZB_P_VOICE_LEVEL,
    FZB_P_VEL_SENS,                /* velocity to amplitude */
    FZB_P_NOISE_LEVEL,
    FZB_P_NOISE_COLOUR,            /* 0..63 low-pass 200 Hz .. 20 kHz, 64..127 high-pass 20 Hz .. 10 kHz */
    FZB_P_NOISE_ATTACK,
    FZB_P_NOISE_DECAY,
    FZB_P_OP1,                     /* operator k's field f: FZB_P_OP1 + k * FZB_OPF_COUNT + f (k 0..3 = OP1..OP4) */
    FZB_P_FILTER_TYPE = FZB_P_OP1 + FZB_OPS * FZB_OPF_COUNT,   /* 0 off, 1 low-pass, 2 high-pass, 3 band-pass */
    FZB_P_CUTOFF,
    FZB_P_RESO,
    FZB_P_FENV_AMT,                /* filter envelope, 64 = 0, +-8 octaves */
    FZB_P_FENV_DECAY,
    FZB_P_DRIVE_TYPE,              /* 0 soft clip, 1 hard clip, 2 wavefold, 3 decimate */
    FZB_P_DRIVE,                   /* 0 = bypass */
    FZB_P_PAN,                     /* 64 = centre */
    FZB_P_LEVEL,                   /* 100 = unity */
    FZB_P_DELAY_SEND,
    FZB_P_REVERB_SEND,
    FZB_P_CHOKE,                   /* 0 none, 1..4 */
    FZB_P_MACRO1,                  /* macro values, 64 = no offset */
    FZB_P_MACRO2,
    FZB_P_MACRO3,
    FZB_P_MACRO4,
    FZB_P_COUNT
};
#define FZB_P_OP(k, f) (FZB_P_OP1 + (k) * FZB_OPF_COUNT + (f))

/* master parameters (not lockable) */
enum {
    FZB_M_DLY_SYNC,                /* 0 free time, 1 tempo divisions */
    FZB_M_DLY_DIV,                 /* 0..15: fzb_delay_div_beats */
    FZB_M_DLY_TIME,                /* free: 0..127, 10 ms .. the longest */
    FZB_M_DLY_FEEDBACK,
    FZB_M_DLY_TONE,                /* 64 = flat; below low-pass, above high-pass, in the feedback path */
    FZB_M_DLY_PINGPONG,            /* 0 / 1 */
    FZB_M_DLY_LEVEL,
    FZB_M_REV_SIZE,
    FZB_M_REV_DAMP,
    FZB_M_REV_PREDELAY,            /* 0..127: 0 .. 100 ms */
    FZB_M_REV_LEVEL,
    FZB_M_COMP_AMOUNT,             /* 0 = off */
    FZB_M_COMP_ATTACK,
    FZB_M_COMP_RELEASE,
    FZB_M_COMP_MAKEUP,
    FZB_M_CRUSH_RATE,              /* 0 = no rate reduction */
    FZB_M_CRUSH_BITS,              /* 0 = 16 bits .. 127 = 2 bits */
    FZB_M_CRUSH_MIX,               /* 0 = dry */
    FZB_M_COUNT
};

typedef struct {
    uint8_t param;                 /* FZB_P_*; FZB_P_COUNT = unused slot */
    int8_t depth;                  /* -64..63: the target's offset at the macro's extremes */
} fzb_macro_target_t;

typedef struct {
    uint8_t p[FZB_P_COUNT];
    fzb_macro_target_t macro[FZB_MACROS][FZB_MACRO_TARGETS];
} fzb_sound_t;

typedef struct {
    uint8_t p[FZB_M_COUNT];
} fzb_master_t;

typedef struct {
    uint8_t param, value;
} fzb_lock_t;

/* parameter table: screen label (8 characters at most), range, default */
typedef struct {
    const char *label;
    uint8_t lo, hi, def;
} fzb_param_info_t;
extern const fzb_param_info_t fzb_sound_info[FZB_P_COUNT];
extern const fzb_param_info_t fzb_master_info[FZB_M_COUNT];
extern const float fzb_ratio_table[32];
extern const float fzb_delay_div_beats[16];
extern const char *const fzb_delay_div_label[16];
/* the algorithms, for the screen's diagrams: modulation links in the order 3<-4, 2<-3, 2<-4, 1<-2, 1<-3, 1<-4 (1 = linked)
 * and which operators are carriers */
extern const uint8_t fzb_algo_mod[FZB_ALGOS][6];
extern const uint8_t fzb_algo_car[FZB_ALGOS][FZB_OPS];
extern const char *const fzb_algo_label[FZB_ALGOS];

void fzb_sound_init(fzb_sound_t *s);           /* defaults: a plain sine voice */
void fzb_master_init(fzb_master_t *m);         /* defaults: effects at rest */

/* ----------------------------------------------------------------------------------------------------- state --- */
typedef struct {                   /* attack-hold-decay envelope, exponential decay by multiplication */
    float v, mul, add;
    uint32_t left;                 /* samples left in this stage (decay: ends below FZB_ENV_FLOOR, checked per chunk) */
    uint8_t stage;                 /* FZB_ENV_* */
    uint8_t choked;                /* fading fast: a choke group cut it */
    uint32_t att_n, hold_n;
    float att_inc, dec_mul;
} fzb_env_t;

typedef struct {                   /* topology-preserving state-variable filter */
    float ic1, ic2, a1, a2, a3, k;
} fzb_svf_t;

typedef struct {
    uint32_t phase, inc;
    float lvl, lvl_to;             /* level, ramped across a chunk */
    float vel_gain;
    fzb_env_t env;
} fzb_op_t;

typedef struct {
    uint8_t active;                /* sounding: the amp envelope not done */
    uint8_t tail;                  /* chunks left for the filter to ring out once the voice ends */
    uint8_t eff[FZB_P_COUNT];      /* the values in force: kit, then locks, then macros */
    uint8_t lock_on[FZB_P_COUNT];
    uint8_t lock_val[FZB_P_COUNT];
    uint32_t gen;                  /* the sound's generation these were made from */
    float vel;
    /* FM */
    fzb_op_t op[FZB_OPS];
    float mtx[6];                  /* modulation depths in turns: 3<-4, 2<-3, 2<-4, 1<-2, 1<-3, 1<-4 */
    float car[FZB_OPS];            /* carrier gains */
    float fb_depth, fb1, fb2;      /* feedback on operator 4: depth in turns, its last two outputs */
    float base_note;               /* TUNE + FINE, semitones */
    float penv, penv_amt, penv_mul_per_frame_log2;
    float inc_scale;               /* phase increment of 1 Hz */
    float ratio[FZB_OPS];          /* 0 = fixed: op inc is fixed_inc */
    uint32_t fixed_inc[FZB_OPS];
    float base_hz_last;
    /* noise */
    fzb_svf_t nsvf;
    uint8_t nmode;                 /* 0 low-pass, 1 high-pass */
    fzb_env_t nenv;
    float nlvl;
    /* amp */
    fzb_env_t aenv;
    float alvl;
    float declick, declick_mul;
    float last_out;
    /* filter */
    fzb_svf_t fsvf;
    uint8_t ftype;
    float fcut_oct, fenv, fenv_amt_oct, fenv_mul_log2;
    /* drive */
    uint8_t dtype;
    float dgain, dmakeup, dhold;
    float dphase, dstep;
    /* mix, ramped across a chunk to its targets */
    float gl, gr, gd, gv;
    float gl_to, gr_to, gd_to, gv_to;
} fzb_voice_t;

typedef struct {
    int16_t *l, *r;
    uint32_t len;
    uint32_t w;
    float d, d_to;                 /* delay in frames, slewed */
    float tone_l, tone_r, tone_a;  /* one-pole in the feedback path */
    uint8_t tone_hp;
    float fb, level;
    uint8_t pingpong;
} fzb_delay_t;

#define FZB_REV_LINES 8
typedef struct {
    int16_t *line[FZB_REV_LINES];
    uint32_t len[FZB_REV_LINES], w[FZB_REV_LINES];
    float g[FZB_REV_LINES], damp[FZB_REV_LINES];
    float lp_a;
    int16_t *ap[2];
    uint32_t ap_len[2], ap_w[2];
    int16_t *pre;
    uint32_t pre_len, pre_w, pre_d;
    float level;
} fzb_reverb_t;

typedef struct {
    float env, att, rel;
    float gain, gain_to, gain_step;
    float thr_db, slope, makeup;
    uint8_t on;
    uint32_t n;
    float gr_db;                   /* deepest gain reduction in the last render, dB (0 or negative) */
} fzb_comp_t;

typedef struct {
    float step, ph, hold_l, hold_r;
    float q, inv_q;
    float mix;
    uint8_t on;
} fzb_crush_t;

#define FZB_LIM_LA 32u
typedef struct {
    float dl[FZB_LIM_LA], dr[FZB_LIM_LA];
    float gmin[FZB_LIM_LA + 1u];
    float box[FZB_LIM_LA], box_sum;
    float h, rel;
    uint32_t i;
    float ceiling;
} fzb_limiter_t;

typedef struct {
    uint32_t offset;
    uint8_t track, nlocks;
    float vel;
    fzb_lock_t locks[FZB_STEP_LOCKS];
} fzb_event_t;

typedef struct {
    float fs;                      /* sample rate, Hz */
    float tempo;                   /* beats a minute, for the delay's divisions */
    fzb_sound_t sound[FZB_TRACKS];
    uint32_t gen[FZB_TRACKS];
    fzb_master_t master;
    uint32_t master_gen, master_gen_used;
    fzb_voice_t voice[FZB_TRACKS];
    fzb_delay_t delay;
    fzb_reverb_t reverb;
    fzb_comp_t comp;
    fzb_crush_t crush;
    fzb_limiter_t lim;
    uint32_t rng;
    fzb_event_t ev[FZB_MAX_EVENTS];
    uint32_t nev;
    uint32_t dropped;              /* triggers refused: the queue was full */
    /* the chunk's buses */
    float dry_l[FZB_CHUNK], dry_r[FZB_CHUNK], dly_l[FZB_CHUNK], dly_r[FZB_CHUNK], rev[FZB_CHUNK];
    float vbuf[FZB_CHUNK];
} fzb_engine_t;

uint32_t fzb_engine_mem_bytes(float fs);
int fzb_engine_init(fzb_engine_t *e, float fs, void *mem, uint32_t mem_bytes);   /* 0 = ready; -1 not enough memory */
void fzb_engine_seed(fzb_engine_t *e, uint32_t seed);   /* the noise and any randomness start from here */
void fzb_set_tempo(fzb_engine_t *e, float bpm);
static inline void fzb_sound_changed(fzb_engine_t *e, int t) { e->gen[t]++; }
static inline void fzb_master_changed(fzb_engine_t *e) { e->master_gen++; }
/* a hit on track t (0..7), velocity 0..1, with its step locks (n of them, at most FZB_STEP_LOCKS, may be 0), offset
 * frames into the next fzb_render. 0 = queued; -1 refused (queue full, bad track, too many locks) */
int fzb_trigger(fzb_engine_t *e, int t, float vel, const fzb_lock_t *locks, uint32_t n, uint32_t offset);
void fzb_render(fzb_engine_t *e, float *lr, uint32_t frames);
int fzb_track_active(const fzb_engine_t *e, int t);
float fzb_comp_gr_db(const fzb_engine_t *e);

#endif
