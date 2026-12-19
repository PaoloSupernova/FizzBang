/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* .fzb files for the tests that drive the app from outside (tests/companion_test.py, the emulator's checks):
 *   fzb_tool make SEED DENSITY OUT   a random project, sanitised, written as a .fzb (DENSITY 0..100 % of steps on)
 *   fzb_tool groove OUT              a plain project that plays: the INIT kit, a 16-step beat on tracks 1, 2 and 4
 *   fzb_tool render FILE N|song OUT  its pattern 1 N times, or its song, as the emulator's WAV export makes it
 *                                    (app/engine/offline.c, 256 frames a call, 24-bit as app/web/emu/app.js rounds)
 *   fzb_tool kits                    the factory kits: number, name, style, tempo, patterns, song rows
 *   fzb_tool kit-fzb K OUT           kit K's demo as a .fzb
 *   fzb_tool kit-demo K N|song OUT   kit K's demo rendered: its pattern 1 N times, or its song (a WAV)
 *   fzb_tool kit-hit K T VEL OUT [dry]   one hit of kit K's track T (1..8) at velocity VEL (1..127), 2 s, as raw
 *                                    32-bit float stereo; dry: no delay, reverb or master effects (to measure it)
 *   fzb_tool same A B                the two files load into the same project (exit 0), or not (exit 1)
 *   fzb_tool info FILE               its size, version and name */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fzb_format.h"
#include "project_check.h"
#include "fzb_offline.h"
#include "fzb_kits.h"
#include <math.h>

static fzb_project_t A, B;
static uint8_t buf[FZB_FILE_MAX + 16u];
static fzb_offline_t off;
static int16_t lines[216600u / 2u];
static float lr[512];

static int load(const char *path, fzb_project_t *p)
{
    FILE *f = fopen(path, "rb");
    size_t n;
    int e;
    if (!f)
        return -100;
    n = fread(buf, 1, sizeof buf, f);
    fclose(f);
    e = fzb_load_fzb(p, buf, (uint32_t)n);
    return e;
}

static void put32(FILE *f, uint32_t v) { uint8_t b[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)}; fwrite(b, 1, 4, f); }
static void put16(FILE *f, uint32_t v) { uint8_t b[2] = {(uint8_t)v, (uint8_t)(v >> 8)}; fwrite(b, 1, 2, f); }

static int render(const char *in, const char *what, const char *out)
{
    int song = !strcmp(what, "song"), e = load(in, &A);
    uint32_t total, n, i;
    FILE *f;
    if (e)
        return 1;
    total = fzb_offline_begin(&off, &A, 0, song, song ? 1u : (uint32_t)strtoul(what, 0, 10), 44100u, lines, sizeof lines);
    if (!total || !(f = fopen(out, "wb")))
        return 1;
    fwrite("RIFF", 1, 4, f), put32(f, 36u + total * 6u), fwrite("WAVEfmt ", 1, 8, f), put32(f, 16), put16(f, 1);
    put16(f, 2), put32(f, 44100u), put32(f, 44100u * 6u), put16(f, 6), put16(f, 24), fwrite("data", 1, 4, f);
    put32(f, total * 6u);
    while ((n = fzb_offline_render(&off, &A, lr, 256u)) > 0)
        for (i = 0; i < 2u * n; i++) {
            double v = floor((double)lr[i] * 8388607.0 + 0.5);
            int32_t s = v > 8388607.0 ? 8388607 : v < -8388608.0 ? -8388608 : (int32_t)v;
            uint8_t b[3] = {(uint8_t)s, (uint8_t)(s >> 8), (uint8_t)(s >> 16)};
            fwrite(b, 1, 3, f);
        }
    fclose(f);
    printf("%s: %u frames\n", out, (unsigned)total);
    return 0;
}

static int write_fzb(const fzb_project_t *pr, const char *out)
{
    int32_t n = fzb_save_fzb(pr, buf, sizeof buf);
    FILE *f;
    if (n < 0 || !(f = fopen(out, "wb")))
        return 1;
    fwrite(buf, 1, (size_t)n, f);
    fclose(f);
    printf("%s: %d bytes\n", out, (int)n);
    return 0;
}

static int kit_hit(uint32_t k, uint32_t t, uint32_t vel, const char *out, int dry)
{
    static fzb_engine_t e;
    static float lr[2u * 256u];
    uint32_t i, s;
    FILE *f;
    fzb_kit_demo(k, &A);
    if (dry) {
        for (s = 0; s < FZB_TRACKS; s++)
            A.kit[s].p[FZB_P_DELAY_SEND] = A.kit[s].p[FZB_P_REVERB_SEND] = 0;
        fzb_master_init(&A.master);
    }
    if (fzb_engine_init(&e, 44100.0f, lines, sizeof lines) || !(f = fopen(out, "wb")))
        return 1;
    fzb_project_to_engine(&A, &e);
    fzb_trigger(&e, (int)(t - 1u), (float)vel / 127.0f, 0, 0, 0);
    for (i = 0; i < 2u * 44100u / 256u; i++) {
        fzb_render(&e, lr, 256u);
        fwrite(lr, sizeof lr, 1, f);
    }
    fclose(f);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "kits")) {
        uint32_t k;
        for (k = 0; k < fzb_kit_count(); k++) {
            const fzb_kit_t *kt = fzb_kit(k);
            printf("%u %s (%s) %u.%u BPM, %u patterns, %u song rows\n", (unsigned)k, kt->name, kt->style,
                   kt->tempo10 / 10u, kt->tempo10 % 10u, kt->npatterns, kt->song_len);
        }
        return 0;
    }
    if (argc == 4 && !strcmp(argv[1], "kit-fzb")) {
        fzb_kit_demo((uint32_t)strtoul(argv[2], 0, 10), &A);
        return write_fzb(&A, argv[3]);
    }
    if (argc == 5 && !strcmp(argv[1], "kit-demo")) {
        fzb_kit_demo((uint32_t)strtoul(argv[2], 0, 10), &A);
        if (write_fzb(&A, "/tmp/fzb_tool_demo.fzb"))
            return 1;
        return render("/tmp/fzb_tool_demo.fzb", argv[3], argv[4]);
    }
    if ((argc == 6 || argc == 7) && !strcmp(argv[1], "kit-hit"))
        return kit_hit((uint32_t)strtoul(argv[2], 0, 10), (uint32_t)strtoul(argv[3], 0, 10),
                       (uint32_t)strtoul(argv[4], 0, 10), argv[5], argc == 7);
    if (argc == 5 && !strcmp(argv[1], "make")) {
        int32_t n;
        FILE *f;
        pc_random_project(&A, (uint32_t)strtoul(argv[2], 0, 10), (uint32_t)strtoul(argv[3], 0, 10));
        fzb_project_sanitise(&A);
        n = fzb_save_fzb(&A, buf, sizeof buf);
        if (n < 0 || !(f = fopen(argv[4], "wb")))
            return 1;
        fwrite(buf, 1, (size_t)n, f);
        fclose(f);
        printf("%s: %d bytes\n", argv[4], (int)n);
        return 0;
    }
    if (argc == 5 && !strcmp(argv[1], "render"))
        return render(argv[2], argv[3], argv[4]);
    if (argc == 3 && !strcmp(argv[1], "groove")) {
        uint32_t i;
        int32_t n;
        FILE *f;
        fzb_project_init(&A);
        for (i = 0; i < 16u; i++) {
            if (i % 4u == 0u)
                A.pattern[0].step[0][i] = fzb_step_set_on(FZB_STEP_DEFAULT, 1);
            if (i == 4u || i == 12u)
                A.pattern[0].step[1][i] = fzb_step_set_on(FZB_STEP_DEFAULT, 1);
            A.pattern[0].step[3][i] = fzb_step_set_vel(fzb_step_set_on(FZB_STEP_DEFAULT, 1), 60u + 4u * i);
        }
        n = fzb_save_fzb(&A, buf, sizeof buf);
        if (n < 0 || !(f = fopen(argv[2], "wb")))
            return 1;
        fwrite(buf, 1, (size_t)n, f);
        fclose(f);
        printf("%s: %d bytes\n", argv[2], (int)n);
        return 0;
    }
    if (argc == 4 && !strcmp(argv[1], "same")) {
        int ea = load(argv[2], &A), eb = load(argv[3], &B);
        if (ea || eb) {
            printf("load: %d %d\n", ea, eb);
            return 1;
        }
        return pc_same(&A, &B) ? 0 : 1;
    }
    if (argc == 3 && !strcmp(argv[1], "info")) {
        int e = load(argv[2], &A);
        printf("%s: %s, name \"%s\", tempo %u.%u\n", argv[2], e ? fzb_fmt_error(e) : "ok", A.name, A.tempo10 / 10u,
               A.tempo10 % 10u);
        return e != 0;
    }
    fprintf(stderr, "usage: fzb_tool make SEED DENSITY OUT | groove OUT | render FILE N|song OUT | same A B | info FILE\n");
    return 2;
}
