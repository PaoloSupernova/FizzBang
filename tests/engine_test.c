/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* The engine's unit tests: memory, silence, repeatability, pitch, timing to the frame, envelopes, choke and retrigger
 * without clicks, locks and macros, the delay's timing, the compressor's meter, sample rates, bounds under random
 * settings, and no denormal left in the state. Exit 1 on any failure. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fzb_engine.h"
#include "scenes.h"

#define FM1_RATE (24000000.0f / 544.0f)
#define BLOCK 256u

static int fails, checks;
#define CHECK(cond, ...)                                                                                              \
    do {                                                                                                              \
        checks++;                                                                                                     \
        if (!(cond)) {                                                                                                \
            fails++;                                                                                                  \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);                                                               \
            printf(__VA_ARGS__);                                                                                      \
            printf("\n");                                                                                             \
        }                                                                                                             \
    } while (0)

static fzb_engine_t E;
static void *mem;

static void start(float fs)
{
    uint32_t n = fzb_engine_mem_bytes(fs);
    free(mem);
    mem = malloc(n);
    if (!mem || fzb_engine_init(&E, fs, mem, n)) {
        printf("FAIL: the engine would not start at %.1f Hz\n", (double)fs);
        exit(1);
    }
}

/* render `frames` (whole blocks) into out (stereo), mono sum in mono if given */
static void render(float *out, uint32_t frames)
{
    uint32_t pos;
    for (pos = 0; pos < frames; pos += BLOCK)
        fzb_render(&E, out + 2u * pos, frames - pos < BLOCK ? frames - pos : BLOCK);
}

static void sine_sound(fzb_sound_t *s, int note)
{
    fzb_sound_init(s);
    s->p[FZB_P_ALGO] = 5;                       /* four carriers, only operator 1 at level */
    s->p[FZB_P_TUNE] = (uint8_t)note;
    s->p[FZB_P_AMP_DECAY] = 127;
    s->p[FZB_P_VEL_SENS] = 0;
}

static double freq_by_crossings(const float *lr, uint32_t from, uint32_t to, float fs)
{
    uint32_t i, first = 0, last = 0, n = 0;
    for (i = from + 1u; i < to; i++) {
        if (lr[2u * (i - 1u)] < 0.0f && lr[2u * i] >= 0.0f) {
            /* interpolated crossing, in frames */
            if (!n)
                first = i;
            last = i;
            n++;
        }
    }
    if (n < 2)
        return 0.0;
    return (double)(n - 1u) * (double)fs / (double)(last - first);
}

static void test_memory(void)
{
    uint32_t n = fzb_engine_mem_bytes(FM1_RATE);
    static fzb_engine_t e2;
    void *m = malloc(n);
    CHECK(n > 200000u && n < 240000u, "line memory at the FM-1's rate: %u bytes", n);
    CHECK(fzb_engine_init(&e2, FM1_RATE, m, n - 2u) == -1, "too little memory is refused");
    CHECK(fzb_engine_init(&e2, FM1_RATE, m, n) == 0, "enough memory is taken");
    free(m);
    printf("engine struct %zu bytes, line memory %u bytes\n", sizeof(fzb_engine_t), n);
}

static void test_silence(void)
{
    static float out[2u * BLOCK * 8u];
    uint32_t i, nz = 0;
    start(FM1_RATE);
    render(out, BLOCK * 8u);
    for (i = 0; i < 2u * BLOCK * 8u; i++)
        nz += out[i] != 0.0f;
    CHECK(nz == 0, "no hits, no sound: %u samples not zero", nz);
}

static uint64_t hash_render(uint32_t seed, int scene)
{
    static float out[2u * BLOCK];
    uint64_t h = 1469598103934665603ull;
    uint32_t pos, i, k = 0;
    static scene_t s;
    start(FM1_RATE);
    fzb_engine_seed(&E, seed);
    memset(&s, 0, sizeof s);
    s.secs = 1.0f;
    s.tempo = 120.0f;
    scenes[scene].fn(&E, &s);
    fzb_set_tempo(&E, s.tempo);
    for (pos = 0; pos < 2u * 44100u; pos += BLOCK) {
        while (k < s.nhits && (uint32_t)(s.hits[k].at_s * (double)FM1_RATE + 0.5) < pos + BLOCK) {
            uint32_t at = (uint32_t)(s.hits[k].at_s * (double)FM1_RATE + 0.5);
            fzb_trigger(&E, s.hits[k].track, s.hits[k].vel, s.hits[k].locks, s.hits[k].nlocks, at > pos ? at - pos : 0);
            k++;
        }
        fzb_render(&E, out, BLOCK);
        for (i = 0; i < 2u * BLOCK; i++) {
            uint32_t u = (uint32_t)(int32_t)(out[i] * 8388607.0f);
            h = (h ^ u) * 1099511628211ull;
        }
    }
    return h;
}

static int scene_index(const char *name)
{
    uint32_t i;
    for (i = 0; i < scene_count; i++)
        if (!strcmp(scenes[i].name, name))
            return (int)i;
    return 0;
}

static void test_repeatable(void)
{
    int g = scene_index("groove");
    uint64_t a = hash_render(1234u, g), b = hash_render(1234u, g), c = hash_render(99u, g);
    CHECK(a == b, "the same seed renders the same: %016llx %016llx", (unsigned long long)a, (unsigned long long)b);
    CHECK(a != c, "another seed changes the noise");
}

static void test_pitch(float fs)
{
    static float out[2u * 44100u];
    double f;
    start(fs);
    sine_sound(&E.sound[0], 69);
    fzb_trigger(&E, 0, 1.0f, NULL, 0, 0);
    render(out, 32u * BLOCK);
    f = freq_by_crossings(out, 2000u, 32u * BLOCK, fs);
    CHECK(fabs(f - 440.0) < 0.5, "A4 at %.0f Hz: %.3f Hz", (double)fs, f);

    /* a fixed-frequency operator ignores TUNE */
    start(fs);
    sine_sound(&E.sound[0], 30);
    E.sound[0].p[FZB_P_OP(0, FZB_OPF_MODE)] = 1;
    E.sound[0].p[FZB_P_OP(0, FZB_OPF_FREQ)] = 64;
    fzb_trigger(&E, 0, 1.0f, NULL, 0, 0);
    render(out, 32u * BLOCK);
    f = freq_by_crossings(out, 2000u, 32u * BLOCK, fs);
    {
        double want = 20.0 * pow(2.0, 64.0 / 127.0 * log2(800.0));
        CHECK(fabs(f - want) / want < 0.002, "fixed operator: %.2f Hz, want %.2f Hz", f, want);
    }

    /* a lock on TUNE moves the pitch by its semitones */
    start(fs);
    sine_sound(&E.sound[0], 69);
    {
        fzb_lock_t l = {FZB_P_TUNE, 81};
        fzb_trigger(&E, 0, 1.0f, &l, 1, 0);
    }
    render(out, 32u * BLOCK);
    f = freq_by_crossings(out, 2000u, 32u * BLOCK, fs);
    CHECK(fabs(f - 880.0) < 1.0, "TUNE locked an octave up: %.3f Hz", f);
}

static void test_timing(void)
{
    static float out[2u * BLOCK * 4u];
    uint32_t i, first = 0;
    start(FM1_RATE);
    fzb_sound_init(&E.sound[2]);
    E.sound[2].p[FZB_P_OP(0, FZB_OPF_LEVEL)] = 0;
    E.sound[2].p[FZB_P_NOISE_LEVEL] = 127;
    fzb_trigger(&E, 2, 1.0f, NULL, 0, 300);     /* beyond the first block: lands in the second */
    render(out, BLOCK * 4u);
    for (i = 0; i < BLOCK * 4u; i++)
        if (out[2u * i] != 0.0f) {
            first = i;
            break;
        }
    CHECK(first == 300u + 32u, "a hit at frame 300 sounds at frame 300 plus the limiter's 32: %u", first);
}

static void test_envelope_end(void)
{
    static float out[2u * BLOCK];
    uint32_t b, gone = 0;
    start(FM1_RATE);
    fzb_sound_init(&E.sound[0]);                /* amp decay 80: 154 ms to -60 dB */
    fzb_trigger(&E, 0, 1.0f, NULL, 0, 0);
    for (b = 0; b < 200u; b++) {
        fzb_render(&E, out, BLOCK);
        if (!fzb_track_active(&E, 0)) {
            gone = b * BLOCK;
            break;
        }
    }
    CHECK(gone > (uint32_t)(0.15f * FM1_RATE) && gone < (uint32_t)(0.25f * FM1_RATE),
          "a 154 ms decay frees its track after %.1f ms", (double)gone * 1000.0 / (double)FM1_RATE);
}

static float peak(const float *lr, uint32_t from, uint32_t to)
{
    float p = 0.0f;
    uint32_t i;
    for (i = from; i < to; i++)
        p = fmaxf(p, fmaxf(fabsf(lr[2u * i]), fabsf(lr[2u * i + 1u])));
    return p;
}

static float max_step(const float *lr, uint32_t from, uint32_t to)
{
    float p = 0.0f;
    uint32_t i;
    for (i = from + 1u; i < to; i++)
        p = fmaxf(p, fabsf(lr[2u * i] - lr[2u * (i - 1u)]));
    return p;
}

static void test_choke(void)
{
    static float out[2u * BLOCK * 64u];
    uint32_t at = 40u * BLOCK, lat = 32u;
    float before, after, step_before, step_at;
    start(FM1_RATE);
    sine_sound(&E.sound[0], 57);                /* a long tone in group 1 */
    E.sound[0].p[FZB_P_CHOKE] = 1;
    fzb_sound_init(&E.sound[1]);                /* a silent hit in group 1 chokes it */
    E.sound[1].p[FZB_P_OP(0, FZB_OPF_LEVEL)] = 0;
    E.sound[1].p[FZB_P_CHOKE] = 1;
    fzb_trigger(&E, 0, 1.0f, NULL, 0, 0);
    render(out, at);
    fzb_trigger(&E, 1, 1.0f, NULL, 0, 0);
    render(out + 2u * at, 24u * BLOCK);
    before = peak(out, at - 2000u, at);
    after = peak(out, at + lat + (uint32_t)(0.010f * FM1_RATE), at + lat + (uint32_t)(0.012f * FM1_RATE));
    step_before = max_step(out, at - 2000u, at);
    step_at = max_step(out, at, at + lat + 400u);
    CHECK(after < before * 0.001f, "choked to below -60 dB in 10 ms: %.2e of %.2e", (double)after, (double)before);
    CHECK(step_at <= step_before * 1.05f, "the choke fades, no click: step %.4f against %.4f", (double)step_at,
          (double)step_before);
}

static void test_retrigger(void)
{
    /* the same note retriggered mid-wave, against the same note on a silent track: the difference is what is left of
     * the old note, which must fade, not jump */
    static float a[2u * BLOCK * 32u], b[2u * BLOCK * 32u], d[2u * BLOCK * 32u];
    uint32_t at = 10u * BLOCK + 37u, lat = 32u, i;
    float step_before, step_at;
    int pass;
    for (pass = 0; pass < 2; pass++) {
        start(FM1_RATE);
        sine_sound(&E.sound[0], 57);
        if (!pass)
            fzb_trigger(&E, 0, 1.0f, NULL, 0, 0);
        fzb_trigger(&E, 0, 1.0f, NULL, 0, at);
        render(pass ? b : a, 32u * BLOCK);
    }
    for (i = 0; i < 2u * BLOCK * 32u; i++)
        d[i] = a[i] - b[i];
    step_before = max_step(a, at - 2000u, at);
    step_at = max_step(d, at + lat - 4u, at + lat + 400u);
    CHECK(step_at <= step_before, "a retrigger mid-wave does not click: the old note's step %.4f against %.4f",
          (double)step_at, (double)step_before);
    CHECK(peak(d, at + lat + (uint32_t)(0.008f * FM1_RATE), at + lat + (uint32_t)(0.010f * FM1_RATE)) < 0.001f,
          "and has gone 8 ms later");
}

static void test_idle_operator(void)
{
    /* an operator at level 0 skips its sine but keeps its phase: brought up mid-note, it matches one that sounded
     * all along, frame for frame, once its level has ramped */
    static float a[2u * BLOCK * 8u], b[2u * BLOCK * 8u];
    uint32_t i, diff = 0;
    int pass;
    for (pass = 0; pass < 2; pass++) {
        start(FM1_RATE);
        sine_sound(&E.sound[0], 45);
        E.sound[0].p[FZB_P_PENV_AMT] = 100;     /* a pitch sweep: the increments change inside each chunk */
        E.sound[0].p[FZB_P_PENV_DECAY] = 60;
        E.sound[0].p[FZB_P_OP(1, FZB_OPF_COARSE)] = 12;
        E.sound[0].p[FZB_P_OP(1, FZB_OPF_LEVEL)] = pass ? 100 : 0;
        fzb_trigger(&E, 0, 1.0f, NULL, 0, 0);
        render(pass ? b : a, 3u * BLOCK);
        E.sound[0].p[FZB_P_OP(1, FZB_OPF_LEVEL)] = 100;
        fzb_sound_changed(&E, 0);
        render((pass ? b : a) + 2u * 3u * BLOCK, 5u * BLOCK);
    }
    for (i = 2u * (3u * BLOCK + FZB_CHUNK + 32u); i < 2u * BLOCK * 8u; i++)
        diff += a[i] != b[i];
    CHECK(diff == 0, "a muted operator keeps its phase: %u samples differ", diff);
}

static void test_locks_macros(void)
{
    static float out[2u * BLOCK];
    fzb_lock_t l[2] = {{FZB_P_TUNE, 40}, {FZB_P_MACRO1, 127}};
    fzb_voice_t *v = &E.voice[0];
    start(FM1_RATE);
    fzb_sound_init(&E.sound[0]);
    E.sound[0].p[FZB_P_AMP_DECAY] = 70;
    E.sound[0].macro[0][0].param = FZB_P_AMP_DECAY;
    E.sound[0].macro[0][0].depth = 40;
    E.sound[0].macro[0][1].param = FZB_P_ALGO;   /* a range of 0..7: the offset is clamped */
    E.sound[0].macro[0][1].depth = 63;
    fzb_trigger(&E, 0, 1.0f, l, 2, 0);
    fzb_render(&E, out, BLOCK);
    CHECK(v->eff[FZB_P_TUNE] == 40, "a lock is in force on its hit: %u", v->eff[FZB_P_TUNE]);
    CHECK(v->eff[FZB_P_AMP_DECAY] == 70 + 63 * 40 / 64, "a macro's offset: %u", v->eff[FZB_P_AMP_DECAY]);
    CHECK(v->eff[FZB_P_ALGO] == 7, "a macro's offset stays in range: %u", v->eff[FZB_P_ALGO]);
    fzb_trigger(&E, 0, 1.0f, NULL, 0, 0);
    fzb_render(&E, out, BLOCK);
    CHECK(v->eff[FZB_P_TUNE] == E.sound[0].p[FZB_P_TUNE], "the next hit has the kit's value again");
    CHECK(v->eff[FZB_P_AMP_DECAY] == 70, "and the macro at rest again");
    /* an edit of the kit reaches a sounding voice at the next chunk */
    E.sound[0].p[FZB_P_PAN] = 0;
    fzb_sound_changed(&E, 0);
    fzb_render(&E, out, BLOCK);
    CHECK(v->eff[FZB_P_PAN] == 0 && v->gr_to == 0.0f, "an edit reaches the sounding voice");
    CHECK(fzb_trigger(&E, 0, 1.0f, l, FZB_STEP_LOCKS + 1u, 0) == -1, "more locks than a hit takes are refused");
}

static void test_delay_time(void)
{
    static float out[2u * 44118u];
    uint32_t i, best = 0, from = (uint32_t)(0.4f * FM1_RATE), to = (uint32_t)(0.6f * FM1_RATE);
    float b = 0.0f;
    start(FM1_RATE);
    fzb_sound_init(&E.sound[0]);
    E.sound[0].p[FZB_P_OP(0, FZB_OPF_LEVEL)] = 0;
    E.sound[0].p[FZB_P_NOISE_LEVEL] = 127;
    E.sound[0].p[FZB_P_NOISE_DECAY] = 0;        /* a click */
    E.sound[0].p[FZB_P_DELAY_SEND] = 127;
    E.master.p[FZB_M_DLY_DIV] = 9;              /* 1/4: 0.5 s at 120 BPM */
    E.master.p[FZB_M_DLY_FEEDBACK] = 0;
    fzb_set_tempo(&E, 120.0f);
    fzb_trigger(&E, 0, 1.0f, NULL, 0, 0);
    render(out, (uint32_t)(0.7f * FM1_RATE) / BLOCK * BLOCK);
    for (i = from; i < to; i++)
        if (fabsf(out[2u * i]) > b) {
            b = fabsf(out[2u * i]);
            best = i;
        }
    {
        double ms = (double)((int32_t)best - 32 - (int32_t)(0.5f * FM1_RATE)) * 1000.0 / (double)FM1_RATE;
        CHECK(b > 0.01f && fabs(ms) < 2.0, "the 1/4 echo at 120 BPM lands within 2 ms of 0.5 s: %+.2f ms", ms);
    }
}

static void test_comp_meter(void)
{
    static float out[2u * BLOCK];
    uint32_t b;
    float deepest = 0.0f;
    start(FM1_RATE);
    sine_sound(&E.sound[0], 45);
    E.sound[0].p[FZB_P_LEVEL] = 127;
    E.master.p[FZB_M_COMP_AMOUNT] = 127;
    fzb_master_changed(&E);
    fzb_trigger(&E, 0, 1.0f, NULL, 0, 0);
    for (b = 0; b < 40u; b++) {
        fzb_render(&E, out, BLOCK);
        deepest = fminf(deepest, fzb_comp_gr_db(&E));
    }
    CHECK(deepest < -3.0f, "the compressor's meter shows its gain reduction: %.1f dB", (double)deepest);
}

static uint32_t hrng = 12345u;
static uint32_t rnd(uint32_t n)
{
    hrng ^= hrng << 13;
    hrng ^= hrng >> 17;
    hrng ^= hrng << 5;
    return hrng % n;
}

static int subnormal(float x) { return fpclassify(x) == FP_SUBNORMAL; }

static void test_random_settings(void)
{
    static float out[2u * BLOCK];
    uint32_t run, i, t, b, bad = 0, over = 0, denorm = 0;
    for (run = 0; run < 200u; run++) {
        start(run & 1u ? FM1_RATE : 48000.0f);
        for (t = 0; t < FZB_TRACKS; t++) {
            fzb_sound_t *s = &E.sound[t];
            for (i = 0; i < FZB_P_COUNT; i++)
                s->p[i] = (uint8_t)(fzb_sound_info[i].lo + rnd(fzb_sound_info[i].hi - fzb_sound_info[i].lo + 1u));
            for (i = 0; i < FZB_MACROS; i++) {
                s->macro[i][0].param = (uint8_t)rnd(FZB_P_COUNT + 1u);
                s->macro[i][0].depth = (int8_t)((int)rnd(128u) - 64);
            }
        }
        for (i = 0; i < FZB_M_COUNT; i++)
            E.master.p[i] = (uint8_t)(fzb_master_info[i].lo + rnd(fzb_master_info[i].hi - fzb_master_info[i].lo + 1u));
        fzb_set_tempo(&E, 40.0f + (float)rnd(200u));
        for (b = 0; b < 24u; b++) {
            uint32_t hits = rnd(4u);
            while (hits--) {
                fzb_lock_t l[3];
                uint32_t k, nl = rnd(4u);
                for (k = 0; k < nl; k++) {
                    l[k].param = (uint8_t)rnd(FZB_P_COUNT);
                    l[k].value = (uint8_t)rnd(128u);
                }
                fzb_trigger(&E, (int)rnd(FZB_TRACKS), (float)rnd(128u) / 127.0f, l, nl, rnd(BLOCK));
            }
            fzb_render(&E, out, BLOCK);
            for (i = 0; i < 2u * BLOCK; i++) {
                if (!isfinite(out[i]))
                    bad++;
                if (fabsf(out[i]) > 1.0f)
                    over++;
            }
        }
        for (t = 0; t < FZB_TRACKS; t++) {
            fzb_voice_t *v = &E.voice[t];
            denorm += subnormal(v->fsvf.ic1) + subnormal(v->fsvf.ic2) + subnormal(v->nsvf.ic1) +
                      subnormal(v->nsvf.ic2) + subnormal(v->fb1) + subnormal(v->aenv.v) + subnormal(v->declick);
        }
        for (i = 0; i < FZB_REV_LINES; i++)
            denorm += subnormal(E.reverb.damp[i]);
        denorm += subnormal(E.delay.tone_l) + subnormal(E.comp.env) + subnormal(E.lim.h);
    }
    CHECK(bad == 0, "random settings: %u samples not finite", bad);
    CHECK(over == 0, "random settings: %u samples past full scale", over);
    CHECK(denorm == 0, "random settings: %u denormals left in the state", denorm);
}

static void test_rates(void)
{
    static const float rates[] = {32000.0f, 44100.0f, 48000.0f, 96000.0f};
    static float out[2u * BLOCK];
    uint32_t r, b, i, bad;
    for (r = 0; r < 4u; r++) {
        start(rates[r]);
        for (i = 0; i < FZB_TRACKS; i++)
            fzb_trigger(&E, (int)i, 1.0f, NULL, 0, i * 20u);
        bad = 0;
        for (b = 0; b < 100u; b++) {
            fzb_render(&E, out, BLOCK);
            for (i = 0; i < 2u * BLOCK; i++)
                bad += !isfinite(out[i]) || fabsf(out[i]) > 1.0f;
        }
        CHECK(bad == 0, "%.0f Hz: %u bad samples", (double)rates[r], bad);
    }
}

static void test_tables(void)
{
    uint32_t a, k, car;
    for (a = 0; a < FZB_ALGOS; a++) {
        car = 0;
        for (k = 0; k < FZB_OPS; k++)
            car += fzb_algo_car[a][k];
        CHECK(car >= 1u, "algorithm %u has a carrier", a);
        /* a modulated operator's modulator is never a carrier: 3<-4, 2<-3, 2<-4, 1<-2, 1<-3, 1<-4 */
        CHECK(!(fzb_algo_mod[a][0] && fzb_algo_car[a][3]) && !(fzb_algo_mod[a][2] && fzb_algo_car[a][3]) &&
                  !(fzb_algo_mod[a][5] && fzb_algo_car[a][3]) && !(fzb_algo_mod[a][1] && fzb_algo_car[a][2]) &&
                  !(fzb_algo_mod[a][4] && fzb_algo_car[a][2]) && !(fzb_algo_mod[a][3] && fzb_algo_car[a][1]),
              "algorithm %u: no operator both modulates and sounds", a);
    }
    for (k = 0; k < FZB_P_COUNT; k++)
        CHECK(fzb_sound_info[k].label && strlen(fzb_sound_info[k].label) <= 8u && fzb_sound_info[k].def >= fzb_sound_info[k].lo &&
                  fzb_sound_info[k].def <= fzb_sound_info[k].hi,
              "sound parameter %u: label and default", k);
    for (k = 0; k < FZB_M_COUNT; k++)
        CHECK(strlen(fzb_master_info[k].label) <= 8u, "master parameter %u: label", k);
}

static void test_queue(void)
{
    uint32_t i;
    int last = 0;
    start(FM1_RATE);
    for (i = 0; i < FZB_MAX_EVENTS + 1u; i++)
        last = fzb_trigger(&E, 0, 1.0f, NULL, 0, i);
    CHECK(last == -1 && E.dropped == 1u, "a full queue refuses and counts: %d, %u", last, E.dropped);
    CHECK(fzb_trigger(&E, 8, 1.0f, NULL, 0, 0) == -1, "track 9 does not exist");
}

int main(void)
{
    test_memory();
    test_tables();
    test_silence();
    test_repeatable();
    test_pitch(FM1_RATE);
    test_pitch(48000.0f);
    test_timing();
    test_envelope_end();
    test_choke();
    test_retrigger();
    test_idle_operator();
    test_locks_macros();
    test_delay_time();
    test_comp_meter();
    test_rates();
    test_queue();
    test_random_settings();
    free(mem);
    printf("engine tests: %d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
