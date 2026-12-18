/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* fzb_render: the engine offline. Plays the test scenes (host/scenes.c) in 256-frame blocks at the FM-1's rate,
 * writes 24-bit stereo WAV files, and prints a hash of each render for the golden tests.
 *
 *   fzb_render --list                      the scenes
 *   fzb_render [--scene NAME] [--wav DIR]  render (all scenes, or one), print: name hash peak frames
 *   fzb_render --check FILE                compare with a golden file; exit 1 on any difference
 *   fzb_render --write FILE                write the golden file
 *   fzb_render --rate HZ                   another sample rate (the golden file is for the FM-1's)
 *   fzb_render --time                      host timing per block (not a guide to the FM-1's: docs/RAM_FLASH_BUDGET.md)
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "fzb_engine.h"
#include "scenes.h"
#include "fzb_seq.h"

#define BLOCK 256u
#define FM1_RATE (24000000.0f / 544.0f)

typedef struct {
    uint64_t hash;
    float peak;
    uint32_t frames;
    double worst_us, mean_us;
} result_t;

static fzb_engine_t eng;

static void put_le(FILE *f, uint32_t v, int n)
{
    while (n--) {
        fputc((int)(v & 0xFFu), f);
        v >>= 8;
    }
}

static void wav_header(FILE *f, uint32_t frames, uint32_t rate)
{
    uint32_t data = frames * 2u * 3u;
    fwrite("RIFF", 1, 4, f);
    put_le(f, 36u + data, 4);
    fwrite("WAVEfmt ", 1, 8, f);
    put_le(f, 16, 4);
    put_le(f, 1, 2);                            /* PCM */
    put_le(f, 2, 2);
    put_le(f, rate, 4);
    put_le(f, rate * 6u, 4);
    put_le(f, 6, 2);
    put_le(f, 24, 2);
    fwrite("data", 1, 4, f);
    put_le(f, data, 4);
}

static double now_us(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e6 + (double)ts.tv_nsec * 1e-3;
}

static fzb_seq_t seq;

static int run(const scene_entry_t *se, float fs, const char *wavdir, result_t *r)
{
    static scene_t s;
    static float buf[2 * BLOCK];
    uint32_t bytes = fzb_engine_mem_bytes(fs), total, pos, hi = 0, i, j, blocks = 0;
    void *mem = malloc(bytes);
    FILE *w = NULL;
    uint64_t h = 1469598103934665603ull;
    double sum = 0.0;
    if (!mem || fzb_engine_init(&eng, fs, mem, bytes)) {
        fprintf(stderr, "%s: the engine would not start\n", se->name);
        free(mem);
        return -1;
    }
    memset(&s, 0, sizeof s);
    s.name = se->name;
    s.secs = 1.0f;
    s.tempo = 120.0f;
    se->fn(&eng, &s);
    fzb_set_tempo(&eng, s.tempo);
    for (i = 0; i < FZB_TRACKS; i++)
        fzb_sound_changed(&eng, (int)i);
    fzb_master_changed(&eng);
    if (s.project) {                            /* a sequencer scene */
        fzb_project_to_engine(s.project, &eng);
        fzb_seq_init(&seq, fs);
        fzb_seq_play(&seq, s.project, s.from_song);
    }
    for (i = 1; i < s.nhits; i++) {             /* by time, arrival order kept */
        scene_hit_t x = s.hits[i];
        for (j = i; j > 0 && s.hits[j - 1].at_s > x.at_s; j--)
            s.hits[j] = s.hits[j - 1];
        s.hits[j] = x;
    }
    total = (uint32_t)((double)s.secs * (double)fs + 0.5);
    total = (total + BLOCK - 1u) / BLOCK * BLOCK;
    if (wavdir) {
        char path[512];
        snprintf(path, sizeof path, "%s/%s.wav", wavdir, se->name);
        w = fopen(path, "wb");
        if (!w) {
            fprintf(stderr, "%s: cannot write %s\n", se->name, path);
            free(mem);
            return -1;
        }
        wav_header(w, total, (uint32_t)(fs + 0.5f));
    }
    r->peak = 0.0f;
    r->worst_us = 0.0;
    for (pos = 0; pos < total; pos += BLOCK) {
        double t0, dt;
        while (hi < s.nhits) {
            uint32_t at = (uint32_t)(s.hits[hi].at_s * (double)fs + 0.5);
            if (at >= pos + BLOCK)
                break;
            fzb_trigger(&eng, s.hits[hi].track, s.hits[hi].vel, s.hits[hi].locks, s.hits[hi].nlocks,
                        at > pos ? at - pos : 0u);
            hi++;
        }
        t0 = now_us();
        if (s.project) {
            uint32_t bar = (uint32_t)((double)pos / (double)fs / 2.0);   /* a bar at 120 BPM */
            seq.fill = (uint8_t)(bar >= s.fill_from && bar < s.fill_to);
            fzb_seq_render(&seq, s.project, &eng, BLOCK);
        }
        fzb_render(&eng, buf, BLOCK);
        dt = now_us() - t0;
        sum += dt;
        blocks++;
        if (dt > r->worst_us)
            r->worst_us = dt;
        for (i = 0; i < 2u * BLOCK; i++) {
            int32_t q = (int32_t)(buf[i] * 8388607.0f);
            uint32_t u = (uint32_t)q;
            float a = buf[i] < 0.0f ? -buf[i] : buf[i];
            for (j = 0; j < 4; j++) {
                h ^= (u >> (8u * j)) & 0xFFu;
                h *= 1099511628211ull;
            }
            if (a > r->peak)
                r->peak = a;
            if (w)
                put_le(w, u & 0xFFFFFFu, 3);
        }
    }
    if (w)
        fclose(w);
    r->hash = h;
    r->frames = total;
    r->mean_us = blocks ? sum / blocks : 0.0;
    free(mem);
    return 0;
}

static const scene_entry_t *find(const char *name)
{
    uint32_t i;
    for (i = 0; i < scene_count; i++)
        if (!strcmp(scenes[i].name, name))
            return &scenes[i];
    return NULL;
}

int main(int argc, char **argv)
{
    const char *one = NULL, *wavdir = NULL, *check = NULL, *write = NULL;
    float fs = FM1_RATE;
    int timing = 0, i, bad = 0;
    FILE *out = NULL;
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--list")) {
            uint32_t k;
            for (k = 0; k < scene_count; k++)
                puts(scenes[k].name);
            return 0;
        } else if (!strcmp(argv[i], "--scene") && i + 1 < argc) {
            one = argv[++i];
        } else if (!strcmp(argv[i], "--wav") && i + 1 < argc) {
            wavdir = argv[++i];
        } else if (!strcmp(argv[i], "--check") && i + 1 < argc) {
            check = argv[++i];
        } else if (!strcmp(argv[i], "--write") && i + 1 < argc) {
            write = argv[++i];
        } else if (!strcmp(argv[i], "--rate") && i + 1 < argc) {
            fs = (float)atof(argv[++i]);
        } else if (!strcmp(argv[i], "--time")) {
            timing = 1;
        } else {
            fprintf(stderr, "usage: fzb_render [--list] [--scene NAME] [--wav DIR] [--check FILE | --write FILE] "
                            "[--rate HZ] [--time]\n");
            return 2;
        }
    }
    if (write) {
        out = fopen(write, "w");
        if (!out) {
            fprintf(stderr, "cannot write %s\n", write);
            return 2;
        }
        fprintf(out, "# FizzBang engine golden hashes: scene, FNV-1a 64 of the Q23 output. tools: host/fzb_render\n");
        fprintf(out, "# rate %.3f Hz, %u-frame blocks\n", (double)fs, BLOCK);
    }
    if (!check) {
        uint32_t k;
        for (k = 0; k < scene_count; k++) {
            result_t r;
            const scene_entry_t *se = &scenes[k];
            if (one && strcmp(one, se->name))
                continue;
            if (run(se, fs, wavdir, &r))
                return 1;
            if (timing)
                printf("%-16s %016llx  peak %6.2f dBFS  %7u frames  host block mean %6.1f us, worst %6.1f us "
                       "(%.1f %% of %.0f us)\n",
                       se->name, (unsigned long long)r.hash,
                       r.peak > 0.0f ? 20.0 * __builtin_log10((double)r.peak) : -999.0, r.frames, r.mean_us,
                       r.worst_us, 100.0 * r.worst_us / (1e6 * BLOCK / (double)fs), 1e6 * BLOCK / (double)fs);
            else
                printf("%-16s %016llx  peak %6.2f dBFS  %7u frames\n", se->name, (unsigned long long)r.hash,
                       r.peak > 0.0f ? 20.0 * __builtin_log10((double)r.peak) : -999.0, r.frames);
            if (out)
                fprintf(out, "%s %016llx\n", se->name, (unsigned long long)r.hash);
        }
    }
    if (out)
        fclose(out);
    if (check) {
        FILE *g = fopen(check, "r");
        char line[256], name[128];
        unsigned long long want;
        int n = 0;
        if (!g) {
            fprintf(stderr, "cannot read %s\n", check);
            return 2;
        }
        while (fgets(line, sizeof line, g)) {
            result_t r;
            const scene_entry_t *se;
            if (line[0] == '#' || sscanf(line, "%127s %llx", name, &want) != 2)
                continue;
            se = find(name);
            n++;
            if (!se) {
                printf("MISSING %s (in the golden file, not in the renderer)\n", name);
                bad++;
                continue;
            }
            if (run(se, fs, NULL, &r))
                return 1;
            if (r.hash != want) {
                printf("DIFFERS %s: %016llx, golden %016llx\n", name, (unsigned long long)r.hash, want);
                bad++;
            }
        }
        fclose(g);
        printf("golden: %d scenes, %d differ\n", n, bad);
    }
    return bad ? 1 : 0;
}
