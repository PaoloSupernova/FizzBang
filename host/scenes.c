/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* The engine's golden-test scenes. Each covers one part of the engine (an algorithm, a stage, an effect) or the whole
 * at once. The fixture sounds here exist to exercise the engine; FizzBang's factory kits come in Phase 5. */
#include "scenes.h"

/* operator ratio indices into fzb_ratio_table */
enum { R_0_5 = 1, R_1 = 3, R_1_41 = 4, R_2 = 7, R_2_76 = 9, R_3 = 10, R_4_24 = 13, R_5_4 = 15, R_7 = 18, R_9 = 21 };

static void P(fzb_sound_t *s, int id, int v) { s->p[id] = (uint8_t)v; }
static void OP(fzb_sound_t *s, int k, int f, int v) { s->p[FZB_P_OP(k, f)] = (uint8_t)v; }
static void OPR(fzb_sound_t *s, int k, int ratio, int level, int decay)
{
    OP(s, k, FZB_OPF_MODE, 0);
    OP(s, k, FZB_OPF_COARSE, ratio);
    OP(s, k, FZB_OPF_LEVEL, level);
    OP(s, k, FZB_OPF_DECAY, decay);
}
static void OPF(fzb_sound_t *s, int k, int freq, int level, int decay)
{
    OP(s, k, FZB_OPF_MODE, 1);
    OP(s, k, FZB_OPF_FREQ, freq);
    OP(s, k, FZB_OPF_LEVEL, level);
    OP(s, k, FZB_OPF_DECAY, decay);
}

static void hit(scene_t *s, double at, int track, float vel)
{
    scene_hit_t *h;
    if (s->nhits >= SCENE_MAX_HITS)
        return;
    h = &s->hits[s->nhits++];
    h->at_s = at;
    h->track = (uint8_t)track;
    h->vel = vel;
    h->nlocks = 0;
}
static void lock(scene_t *s, int param, int value)    /* on the last hit */
{
    scene_hit_t *h = &s->hits[s->nhits - 1u];
    if (h->nlocks < 4u) {
        h->locks[h->nlocks].param = (uint8_t)param;
        h->locks[h->nlocks].value = (uint8_t)value;
        h->nlocks++;
    }
}

/* ------------------------------------------------------------------------------------------- fixture sounds --- */
static void kick(fzb_sound_t *s)
{
    fzb_sound_init(s);
    P(s, FZB_P_ALGO, 6);
    OPR(s, 0, R_1, 127, 100);
    OPR(s, 1, R_1, 60, 45);
    OPR(s, 2, R_2, 70, 35);
    OPR(s, 3, R_7, 50, 25);
    P(s, FZB_P_TUNE, 33);
    P(s, FZB_P_PENV_AMT, 94);
    P(s, FZB_P_PENV_DECAY, 45);
    P(s, FZB_P_AMP_DECAY, 85);
    P(s, FZB_P_NOISE_LEVEL, 30);
    P(s, FZB_P_NOISE_COLOUR, 100);
    P(s, FZB_P_NOISE_DECAY, 20);
}

static void snare(fzb_sound_t *s)
{
    fzb_sound_init(s);
    P(s, FZB_P_ALGO, 2);
    OPR(s, 0, R_1, 127, 80);
    OPR(s, 1, R_1_41, 60, 50);
    OPR(s, 2, R_2_76, 50, 40);
    OPR(s, 3, R_4_24, 30, 30);
    P(s, FZB_P_TUNE, 50);
    P(s, FZB_P_PENV_AMT, 71);
    P(s, FZB_P_PENV_DECAY, 40);
    P(s, FZB_P_AMP_DECAY, 70);
    P(s, FZB_P_NOISE_LEVEL, 110);
    P(s, FZB_P_NOISE_COLOUR, 90);
    P(s, FZB_P_NOISE_DECAY, 75);
}

static void hat(fzb_sound_t *s, int open)
{
    fzb_sound_init(s);
    P(s, FZB_P_ALGO, 4);
    OPF(s, 0, 96, 90, 60);
    OPF(s, 1, 101, 80, 60);
    OPF(s, 2, 105, 80, 60);
    OPF(s, 3, 110, 100, 60);
    P(s, FZB_P_NOISE_LEVEL, 90);
    P(s, FZB_P_NOISE_COLOUR, 110);
    P(s, FZB_P_NOISE_DECAY, open ? 85 : 35);
    P(s, FZB_P_AMP_DECAY, open ? 85 : 40);
    P(s, FZB_P_FILTER_TYPE, 2);
    P(s, FZB_P_CUTOFF, 90);
    P(s, FZB_P_CHOKE, 1);
}

static void clap(fzb_sound_t *s)
{
    fzb_sound_init(s);
    OP(s, 0, FZB_OPF_LEVEL, 0);
    P(s, FZB_P_NOISE_LEVEL, 127);
    P(s, FZB_P_NOISE_COLOUR, 63);
    P(s, FZB_P_NOISE_DECAY, 55);
    P(s, FZB_P_FILTER_TYPE, 3);
    P(s, FZB_P_CUTOFF, 80);
    P(s, FZB_P_RESO, 50);
}

static void tom(fzb_sound_t *s)
{
    fzb_sound_init(s);
    P(s, FZB_P_ALGO, 1);
    OPR(s, 0, R_1, 127, 90);
    OPR(s, 1, R_1_41, 45, 50);
    OPR(s, 2, R_1, 90, 90);
    OPR(s, 3, R_3, 40, 40);
    P(s, FZB_P_TUNE, 43);
    P(s, FZB_P_PENV_AMT, 76);
    P(s, FZB_P_PENV_DECAY, 60);
    P(s, FZB_P_AMP_DECAY, 88);
}

static void metal(fzb_sound_t *s)
{
    fzb_sound_init(s);
    P(s, FZB_P_ALGO, 0);
    OPR(s, 0, R_1, 120, 95);
    OPR(s, 1, R_5_4, 80, 85);
    OPR(s, 2, R_2_76, 70, 80);
    OPR(s, 3, R_9, 60, 70);
    P(s, FZB_P_FEEDBACK, 60);
    P(s, FZB_P_TUNE, 69);
    P(s, FZB_P_AMP_DECAY, 95);
}

static void sweep(fzb_sound_t *s)
{
    fzb_sound_init(s);
    OP(s, 0, FZB_OPF_LEVEL, 0);
    P(s, FZB_P_NOISE_LEVEL, 120);
    P(s, FZB_P_NOISE_COLOUR, 63);
    P(s, FZB_P_NOISE_ATTACK, 70);
    P(s, FZB_P_NOISE_DECAY, 80);
    P(s, FZB_P_FILTER_TYPE, 1);
    P(s, FZB_P_CUTOFF, 40);
    P(s, FZB_P_RESO, 80);
    P(s, FZB_P_FENV_AMT, 110);
    P(s, FZB_P_FENV_DECAY, 85);
}

static void reference(fzb_sound_t *s, int algo)
{
    fzb_sound_init(s);
    P(s, FZB_P_ALGO, algo);
    OPR(s, 0, R_1, 110, 70);
    OPR(s, 1, R_2, 90, 70);
    OPR(s, 2, R_3, 90, 70);
    OPR(s, 3, R_4_24, 90, 70);
    P(s, FZB_P_FEEDBACK, 40);
    P(s, FZB_P_TUNE, 57);
    P(s, FZB_P_AMP_DECAY, 90);
}

/* ----------------------------------------------------------------------------------------------- the scenes --- */
#define ALGO_SCENE(n) \
    static void algo##n(fzb_engine_t *e, scene_t *s) { reference(&e->sound[0], n); s->secs = 0.4f; hit(s, 0.0, 0, 1.0f); }
ALGO_SCENE(0)
ALGO_SCENE(1)
ALGO_SCENE(2)
ALGO_SCENE(3)
ALGO_SCENE(4)
ALGO_SCENE(5)
ALGO_SCENE(6)
ALGO_SCENE(7)

static void feedback(fzb_engine_t *e, scene_t *s)
{
    fzb_sound_t *x = &e->sound[0];
    fzb_sound_init(x);
    P(x, FZB_P_ALGO, 5);
    OP(x, 0, FZB_OPF_LEVEL, 0);
    OPR(x, 3, R_1, 127, 100);
    P(x, FZB_P_FEEDBACK, 127);
    P(x, FZB_P_AMP_DECAY, 95);
    s->secs = 0.3f;
    hit(s, 0.0, 0, 1.0f);
}

#define ONE_SCENE(name, setup, secs_) \
    static void sc_##name(fzb_engine_t *e, scene_t *s) { setup; s->secs = secs_; hit(s, 0.0, 0, 1.0f); }
ONE_SCENE(kick, kick(&e->sound[0]), 0.6f)
ONE_SCENE(snare, snare(&e->sound[0]), 0.6f)
ONE_SCENE(hat, hat(&e->sound[0], 0), 0.3f)
ONE_SCENE(clap, clap(&e->sound[0]), 0.5f)
ONE_SCENE(tom, tom(&e->sound[0]), 0.8f)
ONE_SCENE(metal, metal(&e->sound[0]), 1.0f)
ONE_SCENE(noise_lp, (sweep(&e->sound[0]), P(&e->sound[0], FZB_P_FILTER_TYPE, 0), P(&e->sound[0], FZB_P_NOISE_COLOUR, 20)), 0.5f)
ONE_SCENE(noise_hp, (sweep(&e->sound[0]), P(&e->sound[0], FZB_P_FILTER_TYPE, 0), P(&e->sound[0], FZB_P_NOISE_COLOUR, 110)), 0.5f)
ONE_SCENE(filter_lp, (snare(&e->sound[0]), P(&e->sound[0], FZB_P_FILTER_TYPE, 1), P(&e->sound[0], FZB_P_CUTOFF, 50),
                      P(&e->sound[0], FZB_P_RESO, 90), P(&e->sound[0], FZB_P_FENV_AMT, 104)), 0.6f)
ONE_SCENE(filter_hp, (snare(&e->sound[0]), P(&e->sound[0], FZB_P_FILTER_TYPE, 2), P(&e->sound[0], FZB_P_CUTOFF, 70),
                      P(&e->sound[0], FZB_P_RESO, 60)), 0.6f)
ONE_SCENE(filter_bp, (snare(&e->sound[0]), P(&e->sound[0], FZB_P_FILTER_TYPE, 3), P(&e->sound[0], FZB_P_CUTOFF, 75),
                      P(&e->sound[0], FZB_P_RESO, 100), P(&e->sound[0], FZB_P_FENV_AMT, 30)), 0.6f)
ONE_SCENE(sweep, sweep(&e->sound[0]), 1.2f)
ONE_SCENE(drive_soft, (kick(&e->sound[0]), P(&e->sound[0], FZB_P_DRIVE_TYPE, 0), P(&e->sound[0], FZB_P_DRIVE, 90)), 0.6f)
ONE_SCENE(drive_hard, (kick(&e->sound[0]), P(&e->sound[0], FZB_P_DRIVE_TYPE, 1), P(&e->sound[0], FZB_P_DRIVE, 90)), 0.6f)
ONE_SCENE(drive_fold, (kick(&e->sound[0]), P(&e->sound[0], FZB_P_DRIVE_TYPE, 2), P(&e->sound[0], FZB_P_DRIVE, 90)), 0.6f)
ONE_SCENE(drive_decimate, (kick(&e->sound[0]), P(&e->sound[0], FZB_P_DRIVE_TYPE, 3), P(&e->sound[0], FZB_P_DRIVE, 90)), 0.6f)

static void choke(fzb_engine_t *e, scene_t *s)
{
    hat(&e->sound[0], 1);
    hat(&e->sound[1], 0);
    s->secs = 0.6f;
    hit(s, 0.0, 0, 1.0f);
    hit(s, 0.12, 1, 0.8f);
}

static void ratchet(fzb_engine_t *e, scene_t *s)
{
    snare(&e->sound[0]);
    s->secs = 0.6f;
    hit(s, 0.0, 0, 1.0f);
    hit(s, 0.025, 0, 0.7f);
    hit(s, 0.05, 0, 0.5f);
    hit(s, 0.075, 0, 0.35f);
}

static void locks(fzb_engine_t *e, scene_t *s)
{
    kick(&e->sound[0]);
    s->secs = 1.0f;
    hit(s, 0.0, 0, 1.0f);
    lock(s, FZB_P_TUNE, 33);
    hit(s, 0.25, 0, 1.0f);
    lock(s, FZB_P_TUNE, 40);
    lock(s, FZB_P_FILTER_TYPE, 1);
    lock(s, FZB_P_CUTOFF, 45);
    hit(s, 0.5, 0, 1.0f);
    lock(s, FZB_P_TUNE, 28);
    lock(s, FZB_P_AMP_DECAY, 100);
    hit(s, 0.75, 0, 1.0f);                    /* no locks: back to the kit's sound */
}

static void macros(fzb_engine_t *e, scene_t *s)
{
    fzb_sound_t *x = &e->sound[0];
    snare(x);
    x->macro[0][0].param = FZB_P_AMP_DECAY;
    x->macro[0][0].depth = 40;
    x->macro[0][1].param = FZB_P_NOISE_DECAY;
    x->macro[0][1].depth = 40;
    x->macro[1][0].param = FZB_P_TUNE;
    x->macro[1][0].depth = 24;
    x->macro[1][1].param = FZB_P_NOISE_COLOUR;
    x->macro[1][1].depth = -30;
    s->secs = 1.2f;
    hit(s, 0.0, 0, 1.0f);
    hit(s, 0.4, 0, 1.0f);
    lock(s, FZB_P_MACRO1, 127);
    lock(s, FZB_P_MACRO2, 0);
    hit(s, 0.8, 0, 1.0f);
    lock(s, FZB_P_MACRO2, 127);
}

static void velocity(fzb_engine_t *e, scene_t *s)
{
    snare(&e->sound[0]);
    P(&e->sound[0], FZB_P_VEL_SENS, 127);
    OP(&e->sound[0], 1, FZB_OPF_VEL, 100);
    s->secs = 1.0f;
    hit(s, 0.0, 0, 1.0f);
    hit(s, 0.3, 0, 0.5f);
    hit(s, 0.6, 0, 0.1f);
}

static void delay_common(fzb_engine_t *e, scene_t *s)
{
    clap(&e->sound[0]);
    P(&e->sound[0], FZB_P_DELAY_SEND, 100);
    e->master.p[FZB_M_DLY_FEEDBACK] = 70;
    s->secs = 2.0f;
    s->tempo = 120.0f;
    hit(s, 0.0, 0, 1.0f);
}
static void delay_sync(fzb_engine_t *e, scene_t *s)
{
    delay_common(e, s);
    e->master.p[FZB_M_DLY_DIV] = 8;            /* 1/8D */
}
static void delay_pingpong(fzb_engine_t *e, scene_t *s)
{
    delay_common(e, s);
    e->master.p[FZB_M_DLY_PINGPONG] = 1;
    e->master.p[FZB_M_DLY_TONE] = 90;
}
static void delay_free(fzb_engine_t *e, scene_t *s)
{
    delay_common(e, s);
    e->master.p[FZB_M_DLY_SYNC] = 0;
    e->master.p[FZB_M_DLY_TIME] = 80;
    e->master.p[FZB_M_DLY_TONE] = 30;
}

static void reverb(fzb_engine_t *e, scene_t *s)
{
    snare(&e->sound[0]);
    P(&e->sound[0], FZB_P_REVERB_SEND, 110);
    e->master.p[FZB_M_REV_SIZE] = 90;
    e->master.p[FZB_M_REV_DAMP] = 60;
    e->master.p[FZB_M_REV_PREDELAY] = 20;
    s->secs = 3.0f;
    hit(s, 0.0, 0, 1.0f);
}

/* two bars at 120 BPM on all eight tracks */
static void groove_kit(fzb_engine_t *e)
{
    kick(&e->sound[0]);
    snare(&e->sound[1]);
    hat(&e->sound[2], 0);
    hat(&e->sound[3], 1);
    clap(&e->sound[4]);
    tom(&e->sound[5]);
    metal(&e->sound[6]);
    sweep(&e->sound[7]);
    P(&e->sound[1], FZB_P_REVERB_SEND, 60);
    P(&e->sound[4], FZB_P_DELAY_SEND, 70);
    P(&e->sound[6], FZB_P_DELAY_SEND, 50);
    P(&e->sound[6], FZB_P_REVERB_SEND, 40);
    P(&e->sound[2], FZB_P_PAN, 40);
    P(&e->sound[3], FZB_P_PAN, 40);
    P(&e->sound[6], FZB_P_PAN, 90);
    P(&e->sound[7], FZB_P_LEVEL, 70);
    e->master.p[FZB_M_REV_SIZE] = 70;
    e->master.p[FZB_M_DLY_DIV] = 8;
    e->master.p[FZB_M_DLY_FEEDBACK] = 50;
}
static void groove_hits(scene_t *s, int bars)
{
    int b, i;
    for (b = 0; b < bars; b++) {
        double t0 = b * 2.0;
        for (i = 0; i < 16; i++) {
            double t = t0 + i * 0.125;
            if (i % 4 == 0 || (b == 1 && i == 14))
                hit(s, t, 0, 1.0f);
            if (i == 4 || i == 12)
                hit(s, t, 1, 0.9f);
            if (i % 2 == 0 && i % 4 != 2)
                hit(s, t, 2, i % 4 ? 0.6f : 0.8f);
            if (i % 4 == 2)
                hit(s, t, 3, 0.7f);
            if (b == 1 && i == 12)
                hit(s, t, 4, 1.0f);
            if (i == 7) {
                hit(s, t, 5, 0.8f);
                lock(s, FZB_P_TUNE, b ? 40 : 43);
            }
            if (i % 8 == 3)
                hit(s, t, 6, 0.6f);
            if (i == 15)
                hit(s, t, 7, 0.8f);
        }
    }
}
static void groove(fzb_engine_t *e, scene_t *s)
{
    groove_kit(e);
    s->secs = 4.5f;
    s->tempo = 120.0f;
    groove_hits(s, 2);
}
static void comp(fzb_engine_t *e, scene_t *s)
{
    groove(e, s);
    e->master.p[FZB_M_COMP_AMOUNT] = 100;
    e->master.p[FZB_M_COMP_ATTACK] = 20;
    e->master.p[FZB_M_COMP_RELEASE] = 60;
    e->master.p[FZB_M_COMP_MAKEUP] = 60;
}
static void crush(fzb_engine_t *e, scene_t *s)
{
    groove(e, s);
    e->master.p[FZB_M_CRUSH_RATE] = 60;
    e->master.p[FZB_M_CRUSH_BITS] = 90;
    e->master.p[FZB_M_CRUSH_MIX] = 127;
}

/* the worst case the brief names: all eight tracks hit every 1/64 note (a sixteenth with 4 ratchets), every master
 * effect on, the filter and drive on each track */
static void stress(fzb_engine_t *e, scene_t *s)
{
    int t, i;
    groove_kit(e);
    for (t = 0; t < FZB_TRACKS; t++) {
        fzb_sound_t *x = &e->sound[t];
        if (!x->p[FZB_P_FILTER_TYPE]) {
            P(x, FZB_P_FILTER_TYPE, 1);
            P(x, FZB_P_CUTOFF, 110);
        }
        P(x, FZB_P_DRIVE, 40);
        P(x, FZB_P_DELAY_SEND, 40);
        P(x, FZB_P_REVERB_SEND, 40);
        if (!x->p[FZB_P_NOISE_LEVEL])
            P(x, FZB_P_NOISE_LEVEL, 30);
    }
    e->master.p[FZB_M_COMP_AMOUNT] = 80;
    e->master.p[FZB_M_CRUSH_RATE] = 20;
    e->master.p[FZB_M_CRUSH_BITS] = 40;
    e->master.p[FZB_M_CRUSH_MIX] = 60;
    e->master.p[FZB_M_DLY_PINGPONG] = 1;
    s->secs = 4.0f;
    s->tempo = 120.0f;
    for (i = 0; i < 128; i++)
        for (t = 0; t < FZB_TRACKS; t++)
            hit(s, i * 0.03125, t, (i & 3) ? 0.7f : 1.0f);
}

const scene_entry_t scenes[] = {
    {"algo0", algo0}, {"algo1", algo1}, {"algo2", algo2}, {"algo3", algo3},
    {"algo4", algo4}, {"algo5", algo5}, {"algo6", algo6}, {"algo7", algo7},
    {"feedback", feedback},
    {"kick", sc_kick}, {"snare", sc_snare}, {"hat", sc_hat}, {"clap", sc_clap},
    {"tom", sc_tom}, {"metal", sc_metal},
    {"noise_lp", sc_noise_lp}, {"noise_hp", sc_noise_hp},
    {"filter_lp", sc_filter_lp}, {"filter_hp", sc_filter_hp}, {"filter_bp", sc_filter_bp}, {"sweep", sc_sweep},
    {"drive_soft", sc_drive_soft}, {"drive_hard", sc_drive_hard}, {"drive_fold", sc_drive_fold},
    {"drive_decimate", sc_drive_decimate},
    {"choke", choke}, {"ratchet", ratchet}, {"locks", locks}, {"macros", macros}, {"velocity", velocity},
    {"delay_sync", delay_sync}, {"delay_pingpong", delay_pingpong}, {"delay_free", delay_free},
    {"reverb", reverb}, {"groove", groove}, {"comp", comp}, {"crush", crush}, {"stress", stress},
};
const uint32_t scene_count = (uint32_t)(sizeof scenes / sizeof scenes[0]);
