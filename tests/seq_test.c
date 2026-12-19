/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* The sequencer's tests: frame-exact step timing, tempo, swing, micro-timing (early across a pattern's end too),
 * ratchets, seeded probability, every step condition, per-track lengths, chains, the song, step locks, mutes and
 * solos, clock out, clock in (start, stop, continue, the measured tempo) and live recording. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fzb_engine.h"
#include "fzb_project.h"
#include "fzb_seq.h"

#define FS (24000000.0f / 544.0f)
#define BLOCK 256u
#define MAXH 4096u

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
static fzb_project_t P;
static fzb_seq_t Q;
static void *mem;
static float buf[2u * BLOCK];

/* what happened, in absolute frames */
typedef struct {
    uint32_t frame;
    uint8_t type, track, vel;
} ev_t;
static ev_t ev[MAXH];
static uint32_t nev, frame_now;

static void setup(void)
{
    uint32_t n = fzb_engine_mem_bytes(FS);
    if (!mem)
        mem = malloc(n);
    fzb_engine_init(&E, FS, mem, n);
    fzb_project_init(&P);
    fzb_seq_init(&Q, FS);
    nev = 0;
    frame_now = 0;
}

static void blocks(uint32_t n)
{
    while (n--) {
        uint32_t i;
        fzb_seq_render(&Q, &P, &E, BLOCK);
        for (i = 0; i < Q.nout && nev < MAXH; i++) {
            ev[nev].frame = frame_now + Q.out[i].offset;
            ev[nev].type = Q.out[i].type;
            ev[nev].track = Q.out[i].track;
            ev[nev].vel = Q.out[i].vel;
            nev++;
        }
        fzb_render(&E, buf, BLOCK);
        frame_now += BLOCK;
    }
}

static uint32_t frames_for(double secs) { return (uint32_t)(secs * (double)FS / BLOCK) + 1u; }

/* the frame the sequencer gives tick T at the project's tempo: the integer accumulator's own result */
static uint32_t tick_frame(uint32_t T)
{
    int64_t per = (int64_t)(FS * 600.0f / ((float)P.tempo10 * 96.0f) * 65536.0f + 0.5f);
    int64_t fx = per * (int64_t)T;
    return (uint32_t)((fx + 65535) / 65536);
}

static uint32_t hits(uint32_t track, uint32_t *frames, uint32_t max)
{
    uint32_t i, n = 0;
    for (i = 0; i < nev; i++)
        if (ev[i].type == FZB_OUT_HIT && ev[i].track == track) {
            if (n < max && frames)
                frames[n] = ev[i].frame;
            n++;
        }
    return n;
}

static void on(uint32_t pat, uint32_t t, uint32_t s) { P.pattern[pat].step[t][s] = fzb_step_set_on(FZB_STEP_DEFAULT, 1); }

static void test_timing(void)
{
    uint32_t f[64], n, k, bad = 0;
    setup();
    for (k = 0; k < 16; k += 4)
        on(0, 0, k);
    fzb_seq_play(&Q, &P, 0);
    blocks(frames_for(7.9));                    /* four bars at 120 BPM: 16 hits */
    n = hits(0, f, 64);
    CHECK(n == 16u, "four bars of quarter notes: %u hits", n);
    for (k = 0; k < n && k < 64u; k++)
        bad += f[k] != tick_frame(k * 96u);
    CHECK(bad == 0, "each hit on its tick's frame: %u off", bad);
    CHECK(n >= 16u && fabs((double)f[15] - 15.0 * 0.5 * (double)FS) < 1.0,
          "after 7.5 s the 16th hit is within a frame of the ideal: %u against %.1f", f[15], 15.0 * 0.5 * (double)FS);
}

static void test_swing_micro(void)
{
    uint32_t f[64], n;
    setup();
    on(0, 0, 0);
    on(0, 0, 1);
    on(0, 1, 1);
    P.swing = 75;
    P.pattern[0].track_swing[1] = 66;
    P.pattern[0].step[0][4] = fzb_step_set_micro(fzb_step_set_on(FZB_STEP_DEFAULT, 1), -11);
    P.pattern[0].step[0][8] = fzb_step_set_micro(fzb_step_set_on(FZB_STEP_DEFAULT, 1), 11);
    P.pattern[0].step[0][12] = fzb_step_set_micro(fzb_step_set_on(FZB_STEP_DEFAULT, 1), -7);
    P.pattern[0].step[0][0] = fzb_step_set_micro(fzb_step_set_on(FZB_STEP_DEFAULT, 1), -5);
    fzb_seq_play(&Q, &P, 0);
    blocks(frames_for(2.1));
    n = hits(0, f, 64);
    CHECK(n >= 6u, "swing and micro-timing: %u hits", n);
    if (n >= 6u) {
        CHECK(f[0] == tick_frame(0), "step 1 at -5 ticks plays at the start of play: %u", f[0]);
        CHECK(f[1] == tick_frame(24 + 12), "global swing 75 %%: step 2 is 12 ticks late");
        CHECK(f[2] == tick_frame(96 - 11), "micro -11 on step 5");
        CHECK(f[3] == tick_frame(192 + 11), "micro +11 on step 9");
        CHECK(f[4] == tick_frame(288 - 7), "micro -7 on step 13");
        CHECK(f[5] == tick_frame(384 - 5), "on the repeat, step 1 at -5 plays before the pattern's end: %u, want %u",
              f[5], tick_frame(384 - 5));
    }
    n = hits(1, f, 64);
    CHECK(n >= 1u && f[0] == tick_frame(24 + 8), "track swing 66 %% overrides: step 2 is 8 ticks late");
}

static void test_ratchets(void)
{
    uint32_t f[16], n;
    setup();
    P.pattern[0].step[2][2] = fzb_step_set_ratchets(fzb_step_set_on(FZB_STEP_DEFAULT, 1), 4, 2);   /* 1/4 */
    P.pattern[0].step[2][6] = fzb_step_set_ratchets(fzb_step_set_on(FZB_STEP_DEFAULT, 1), 3, 4);   /* 1/8 */
    fzb_seq_play(&Q, &P, 0);
    blocks(frames_for(0.9));
    n = hits(2, f, 16);
    CHECK(n == 7u, "a 4-ratchet and a 3-ratchet: %u hits", n);
    if (n == 7u) {
        CHECK(f[0] == tick_frame(48) && f[1] == tick_frame(54) && f[2] == tick_frame(60) && f[3] == tick_frame(66),
              "1/4-step ratchets 6 ticks apart");
        CHECK(f[4] == tick_frame(144) && f[5] == tick_frame(147) && f[6] == tick_frame(150),
              "1/8-step ratchets 3 ticks apart");
    }
}

static void test_probability(void)
{
    uint32_t a[512], b[512], na, nb, i, same = 1;
    setup();
    for (i = 0; i < 16; i++)
        P.pattern[0].step[0][i] = fzb_step_set_prob(fzb_step_set_on(FZB_STEP_DEFAULT, 1), 50);
    P.pattern[0].step[1][0] = fzb_step_set_prob(fzb_step_set_on(FZB_STEP_DEFAULT, 1), 0);
    P.seed = 777;
    fzb_seq_play(&Q, &P, 0);
    blocks(frames_for(50.0));                   /* 25 passes: 400 steps at 50 % */
    na = hits(0, a, 512);
    CHECK(na > 160u && na < 240u, "50 %% of 400 steps: %u", na);
    CHECK(hits(1, 0, 0) == 0u, "0 %% never plays");
    nev = 0;                                    /* the same seed, the same choices */
    frame_now = 0;
    fzb_seq_play(&Q, &P, 0);
    blocks(frames_for(50.0));
    nb = hits(0, b, 512);
    for (i = 0; i < na && i < nb; i++)
        same &= a[i] == b[i];
    CHECK(na == nb && same, "the same seed repeats the same steps: %u, %u", na, nb);
}

static void test_conditions(void)
{
    static const struct {
        uint32_t cond;
        int fill;
        uint32_t want;                          /* a bit a pass, of 8 passes */
    } C[] = {
        {FZB_COND_NONE, 0, 0xFF}, {FZB_COND_FILL, 0, 0x00}, {FZB_COND_FILL, 1, 0xFF}, {FZB_COND_NOT_FILL, 0, 0xFF},
        {FZB_COND_NOT_FILL, 1, 0x00}, {FZB_COND_FIRST, 0, 0x01}, {FZB_COND_NOT_FIRST, 0, 0xFE},
    };
    uint32_t i, a, b;
    for (i = 0; i < sizeof C / sizeof C[0]; i++) {
        uint32_t f[16], n, got = 0, k;
        setup();
        P.pattern[0].length = 4;
        P.pattern[0].step[3][0] = fzb_step_set_cond(fzb_step_set_on(FZB_STEP_DEFAULT, 1), C[i].cond);
        Q.fill = (uint8_t)C[i].fill;
        fzb_seq_play(&Q, &P, 0);
        blocks(frames_for(4.0));                /* 8 passes of 4 steps at 120 BPM */
        n = hits(3, f, 16);
        for (k = 0; k < n && k < 16u; k++)
            got |= 1u << ((uint32_t)((f[k] + 2u) / (uint32_t)(0.5f * FS)) & 31u);
        CHECK((got & 0xFFu) == C[i].want, "condition %u, fill %d: passes %02X, want %02X", C[i].cond, C[i].fill, got & 0xFFu,
              C[i].want);
    }
    for (b = 2; b <= 8u; b++)                  /* each A:B */
        for (a = 1; a <= b; a++) {
            uint32_t f[64], n, got = 0, want = 0, k, cond = fzb_cond_of_ab(a, b);
            setup();
            P.pattern[0].length = 1;            /* a pass a step: 16 passes in 2 s */
            P.pattern[0].step[3][0] = fzb_step_set_cond(fzb_step_set_on(FZB_STEP_DEFAULT, 1), cond);
            fzb_seq_play(&Q, &P, 0);
            blocks(frames_for(2.0));
            n = hits(3, f, 64);
            for (k = 0; k < n && k < 64u; k++)
                got |= 1u << ((uint32_t)((f[k] + 2u) / (uint32_t)(0.125f * FS)) & 31u);
            for (k = 0; k < 16u; k++)
                if (k % b == a - 1u)
                    want |= 1u << k;
            CHECK((got & 0xFFFFu) == want, "%u:%u plays passes %04X, want %04X", a, b, got & 0xFFFFu, want);
        }
    {
        char l[10];
        fzb_cond_label(fzb_cond_of_ab(3, 4), l);
        CHECK(!strcmp(l, "3:4"), "the label of 3:4: %s", l);
        CHECK(fzb_cond_of_ab(9, 4) == 0u && fzb_cond_of_ab(1, 9) == 0u, "A:B out of range is none");
    }
}

static void test_track_length(void)
{
    uint32_t f[64], n, k, bad = 0;
    setup();
    P.pattern[0].track_len[4] = 3;              /* a 3-step track in a 16-step pattern: a polymeter */
    on(0, 4, 0);
    fzb_seq_play(&Q, &P, 0);
    blocks(frames_for(4.0));                    /* two passes of the pattern: 32 steps, hits on 0, 3, 6 .. 30 */
    n = hits(4, f, 64);
    CHECK(n == 11u, "a 3-step track over 32 steps: %u hits", n);
    for (k = 0; k < n && k < 64u; k++)
        bad += f[k] != tick_frame(k * 3u * 24u);
    CHECK(bad == 0, "it runs on across the pattern's repeat: %u off", bad);
}

static void test_chain_song(void)
{
    uint32_t f[64], n, i, stops = 0, stop_frame = 0;
    uint8_t chain[2] = {0, 1};
    setup();
    P.pattern[1].length = 8;
    on(0, 0, 0);
    P.pattern[1].step[0][0] = fzb_step_set_micro(fzb_step_set_on(FZB_STEP_DEFAULT, 1), -8);
    on(1, 0, 4);
    fzb_seq_queue(&Q, chain, 2);
    fzb_seq_play(&Q, &P, 0);
    blocks(frames_for(5.1));                    /* 0 (16), 1 (8), 0, 1: 48 steps = 6 s; 5.1 s covers 3 hits + 2 */
    n = hits(0, f, 64);
    CHECK(n >= 4u, "a chain of 0 and 1: %u hits", n);
    if (n >= 4u) {
        CHECK(f[0] == tick_frame(0), "pattern 0, step 1");
        CHECK(f[1] == tick_frame(384 - 8), "pattern 1, step 1 at -8: before pattern 0 ends");
        CHECK(f[2] == tick_frame(384 + 96), "pattern 1, step 5");
        CHECK(f[3] == tick_frame(576), "pattern 0 again, step 1");
    }
    /* the song: pattern 0 twice, pattern 1 once, then stop */
    setup();
    P.pattern[1].length = 8;
    on(0, 0, 0);
    on(1, 0, 0);
    P.song_len = 2;
    P.song_loop = 0;
    P.song[0].pattern = 0;
    P.song[0].repeats = 2;
    P.song[1].pattern = 1;
    P.song[1].repeats = 1;
    fzb_seq_play(&Q, &P, 1);
    blocks(frames_for(6.0));
    n = hits(0, f, 64);
    for (i = 0; i < nev; i++)
        if (ev[i].type == FZB_OUT_STOP) {
            stops++;
            stop_frame = ev[i].frame;
        }
    CHECK(n == 3u, "the song plays 0, 0, 1: %u hits", n);
    CHECK(stops == 1u && stop_frame == tick_frame(384 * 2 + 192), "and stops at its end: %u stops at %u", stops,
          stop_frame);
    CHECK(!Q.playing, "stopped");
    /* the song emptied, or cut short, while it plays (an edit on the SONG page): it ends after the pattern playing */
    for (i = 0; i < 2u; i++) {
        setup();
        on(0, 0, 0);
        P.song_len = 3;
        P.song_loop = 0;
        P.song[0].repeats = P.song[1].repeats = P.song[2].repeats = 1;
        fzb_seq_play(&Q, &P, 1);
        blocks(frames_for(2.5));                /* into row 2 (each row is 2 s at 120 BPM) */
        P.song_len = (uint8_t)i;                /* 0: emptied; 1: now shorter than the row playing */
        blocks(frames_for(4.0));
        CHECK(!Q.playing && Q.song_row < FZB_SONG_ROWS, "a song %s while it plays: stopped",
              i ? "cut to one row" : "emptied");
    }
}

static void test_locks_mutes(void)
{
    uint32_t n;
    setup();
    on(0, 5, 0);
    on(0, 6, 0);
    on(0, 7, 0);
    fzb_pattern_set_lock(&P.pattern[0], 5, 0, FZB_P_TUNE, 77);
    P.mutes = 1u << 6;
    Q.solos = 0;
    fzb_seq_play(&Q, &P, 0);
    blocks(2);
    CHECK(E.voice[5].eff[FZB_P_TUNE] == 77, "a step lock reaches the voice: %u", E.voice[5].eff[FZB_P_TUNE]);
    CHECK(hits(6, 0, 0) == 0u, "a muted track does not play");
    setup();
    on(0, 5, 0);
    on(0, 7, 0);
    Q.solos = 1u << 7;
    fzb_seq_play(&Q, &P, 0);
    blocks(2);
    n = hits(5, 0, 0);
    CHECK(n == 0u && hits(7, 0, 0) == 1u, "a solo leaves only its track");
    {
        fzb_pattern_t *pp = &P.pattern[2];
        uint32_t i, s;
        fzb_lock_t l[FZB_STEP_LOCKS + 4];
        int r = 0;
        fzb_pattern_init(pp);
        for (i = 0; i < FZB_STEP_LOCKS + 2u; i++)
            r |= fzb_pattern_set_lock(pp, 1, 3, i, 5);
        CHECK(r == -1 && fzb_pattern_step_lock_count(pp, 1, 3) == FZB_STEP_LOCKS, "a step holds %u locks at most",
              FZB_STEP_LOCKS);
        fzb_pattern_init(pp);
        for (s = 0, r = 0; s < 64u && !r; s++)
            for (i = 0; i < 8u && !r; i++)
                r = fzb_pattern_set_lock(pp, i, s, 3, 9);
        CHECK(r == -1 && pp->nlocks == FZB_PATTERN_LOCKS, "a pattern holds %u locks at most: %u", FZB_PATTERN_LOCKS,
              pp->nlocks);
        CHECK(fzb_pattern_step_locks(pp, 2, 0, l, FZB_STEP_LOCKS) == 1u && l[0].param == 3 && l[0].value == 9,
              "a step's locks read back");
    }
}

static void test_clock_out(void)
{
    uint32_t i, clocks = 0, starts = 0, first = 0, last = 0, bad = 0;
    setup();
    fzb_seq_play(&Q, &P, 0);
    blocks(frames_for(2.0));
    for (i = 0; i < nev; i++) {
        if (ev[i].type == FZB_OUT_START)
            starts++;
        if (ev[i].type == FZB_OUT_CLOCK) {
            if (clocks)
                bad += ev[i].frame != tick_frame(clocks * 4u);
            else
                first = ev[i].frame;
            last = ev[i].frame;
            clocks++;
        }
    }
    CHECK(starts == 1u && first == 0u, "a Start at the first tick");
    CHECK(clocks >= 96u && clocks <= 98u, "24 clocks a beat: %u in about 2 s", clocks);
    CHECK(bad == 0, "each clock on its tick: %u off (last at %u)", bad, last);
    fzb_seq_stop(&Q);
    nev = 0;
    blocks(1);
    CHECK(nev == 1u && ev[0].type == FZB_OUT_STOP, "a Stop after stopping");
}

static void test_clock_in(void)
{
    double per = (double)FS * 60.0 / (100.0 * 24.0);   /* a master at 100 BPM */
    uint32_t f[64], n, b, k = 0, bad = 0, pulse[512], np = 0;
    double next = 300.0;
    setup();
    for (k = 0; k < 16u; k += 4u)
        on(0, 0, k);
    fzb_seq_set_clock(&Q, FZB_CLOCK_EXTERNAL);
    fzb_seq_clock_in(&Q, 0xFA, 100);            /* Start, then pulses */
    for (b = 0; b < (uint32_t)(3.0 * (double)FS / BLOCK); b++) {
        uint32_t i;
        while (next < (double)(frame_now + BLOCK)) {
            fzb_seq_clock_in(&Q, 0xF8, (uint32_t)next - frame_now);
            if (np < 512u)
                pulse[np++] = (uint32_t)next;
            next += per;
        }
        fzb_seq_render(&Q, &P, &E, BLOCK);
        for (i = 0; i < Q.nout && nev < MAXH; i++) {
            ev[nev].frame = frame_now + Q.out[i].offset;
            ev[nev].type = Q.out[i].type;
            ev[nev].track = Q.out[i].track;
            nev++;
        }
        fzb_render(&E, buf, BLOCK);
        frame_now += BLOCK;
    }
    n = hits(0, f, 64);
    CHECK(n == 5u, "following a 100 BPM clock for 3 s: 5 quarter notes, %u hits", n);
    for (k = 0; k < n && k < 64u && k * 24u < np; k++)   /* quarter notes: hit k on pulse 24k */
        bad += f[k] != pulse[k * 24u];
    CHECK(bad == 0, "each hit on its pulse's frame: %u off", bad);
    CHECK(fzb_seq_ext_bpm10(&Q) >= 998u && fzb_seq_ext_bpm10(&Q) <= 1002u, "the measured tempo: %u",
          fzb_seq_ext_bpm10(&Q));
    fzb_seq_clock_in(&Q, 0xFC, 0);
    blocks(1);
    CHECK(!Q.playing, "a Stop from outside stops it");
    fzb_seq_clock_in(&Q, 0xFB, 0);
    blocks(1);
    CHECK(Q.playing, "a Continue from outside plays on");
}

static void test_record(void)
{
    uint32_t b;
    setup();
    on(0, 4, 10);                               /* on before it is weighed: its hit will be queued */
    fzb_seq_play(&Q, &P, 0);
    for (b = 0; Q.tick <= 5u * 24u + 3u && b < 1000u; b++)
        blocks(1);                              /* to a few ticks past step 6 */
    {
        uint32_t want = (Q.tick - 1u) - 5u * 24u;
        CHECK(fzb_seq_record(&Q, &P, 2, 90, 0) == 0, "recording while playing");
        CHECK(fzb_step_on(P.pattern[0].step[2][5]) && fzb_step_vel(P.pattern[0].step[2][5]) == 90 &&
                  fzb_step_micro(P.pattern[0].step[2][5]) == (int32_t)want,
              "unquantised: step 6 with its timing, %d ticks (want %u)", fzb_step_micro(P.pattern[0].step[2][5]), want);
        fzb_seq_record(&Q, &P, 3, 90, 1);
        CHECK(fzb_step_on(P.pattern[0].step[3][5]) && fzb_step_micro(P.pattern[0].step[3][5]) == 0, "quantised: on the step");
    }
    for (b = 0; Q.tick <= 9u * 24u + 18u && b < 1000u; b++)
        blocks(1);                              /* nearer step 11 than step 10 */
    fzb_seq_record(&Q, &P, 4, 100, 1);         /* step 11 was weighed already, its hit queued: replaced */
    {
        uint32_t before = hits(4, 0, 0);
        blocks(frames_for(0.3));
        CHECK(fzb_step_on(P.pattern[0].step[4][10]), "rounded up to the next step");
        CHECK(hits(4, 0, 0) == before, "and it does not play twice: %u hits", hits(4, 0, 0) - before);
    }
    fzb_seq_stop(&Q);
    CHECK(fzb_seq_record(&Q, &P, 1, 90, 1) == -1, "not while stopped");
}

static void test_select(void)
{
    setup();
    fzb_seq_select(&Q, &P, 5);
    CHECK(Q.cur == 5u, "selected while stopped: at once");
    on(5, 0, 0);
    fzb_seq_play(&Q, &P, 0);
    blocks(1);
    CHECK(hits(0, 0, 0) == 1u, "and it plays");
    fzb_seq_select(&Q, &P, 6);
    blocks(frames_for(1.9));
    CHECK(Q.cur == 5u, "selected while playing: not yet");
    blocks(frames_for(0.3));
    CHECK(Q.cur == 6u, "at the pattern's end");
}

int main(void)
{
    test_timing();
    test_swing_micro();
    test_ratchets();
    test_probability();
    test_conditions();
    test_track_length();
    test_chain_song();
    test_locks_mutes();
    test_clock_out();
    test_clock_in();
    test_record();
    test_select();
    free(mem);
    printf("sequencer tests: %d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
