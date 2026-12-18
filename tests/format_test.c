/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* The format's tests: round trips of .fzb files and store objects, streaming in both directions, the largest sizes, a
 * byte-exact reference file, damaged and cut-short files, a newer version refused, an older or shorter one taking
 * defaults, unknown sections skipped. Exit 1 on any failure.
 *   format_test                     the tests
 *   format_test --write-reference   rewrite tests/golden/reference_v1.fzb (only for a new format version) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fzb_format.h"
#include "project_check.h"

#define REF "tests/golden/reference_v1.fzb"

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

static fzb_project_t A, B, F;
static uint8_t file[FZB_FILE_MAX], file2[FZB_FILE_MAX];

static void reference(fzb_project_t *p)
{
    pc_random_project(p, 20261218u, 40);
}

static void test_round_trip(void)
{
    uint32_t i, ok = 0, valid = 0;
    for (i = 0; i < 100u; i++) {
        int32_t n;
        pc_random_project(&A, 1000u + i, i % 101u);
        fzb_project_sanitise(&A);
        n = fzb_save_fzb(&A, file, sizeof file);
        if (n > 0 && fzb_load_fzb(&B, file, (uint32_t)n) == FZB_FMT_OK && pc_same(&A, &B))
            ok++;
        valid += (uint32_t)pc_valid(&B);
    }
    CHECK(ok == 100u, ".fzb round trip: %u of 100 projects come back the same", ok);
    CHECK(valid == 100u, "each loaded project is valid: %u", valid);
}

static void test_objects(void)
{
    uint32_t i, ok = 0, stamped = 0;
    static uint8_t obj[FZB_OBJECT_MAX];
    for (i = 0; i < 40u; i++) {
        uint32_t k, stamp = 0x9E3779B9u * (i + 1u);
        int32_t n;
        int same = 1, st = 1;
        pc_random_project(&A, 5000u + i, i * 3u % 101u);
        fzb_project_sanitise(&A);
        fzb_project_init(&B);
        n = fzb_save_object_project(&A, obj, sizeof obj);
        st &= n > 0 && fzb_object_stamp(obj, (uint32_t)n) == 0u;
        n = fzb_object_add_stamp(obj, n, sizeof obj, stamp);   /* (half the objects stamped: the loaders skip it) */
        st &= n > 0 && fzb_object_stamp(obj, (uint32_t)n) == stamp;
        same &= n > 0 && fzb_load_object_project(&B, obj, (uint32_t)n) == FZB_FMT_OK;
        for (k = 0; k < FZB_PATTERNS; k++) {
            n = fzb_save_object_pattern(&A.pattern[k], obj, sizeof obj);
            if (k & 1u) {
                n = fzb_object_add_stamp(obj, n, sizeof obj, stamp + k);
                st &= n > 0 && fzb_object_stamp(obj, (uint32_t)n) == stamp + k;
            }
            same &= n > 0 && fzb_load_object_pattern(&B.pattern[k], obj, (uint32_t)n) == FZB_FMT_OK;
        }
        ok += (uint32_t)(same && pc_same(&A, &B));
        stamped += (uint32_t)st;
    }
    CHECK(ok == 40u, "store objects round trip: %u of 40", ok);
    CHECK(stamped == 40u, "save stamps read back, and leave the objects as they were: %u of 40", stamped);
    CHECK(fzb_object_add_stamp(obj, (int32_t)FZB_OBJECT_MAX - 4, FZB_OBJECT_MAX, 1u) == FZB_FMT_E_SPACE,
          "no stamp past an object's room");
    CHECK(fzb_object_stamp(obj, 3u) == 0u, "no stamp read from a scrap");
}

static void test_sizes(void)
{
    static uint8_t obj[FZB_OBJECT_MAX + 64u];
    uint32_t t, s;
    int32_t n;
    fzb_project_init(&A);
    for (s = 0; s < FZB_PATTERNS; s++) {        /* the worst case: each step set, each pattern full of locks */
        fzb_pattern_t *p = &A.pattern[s];
        uint32_t k = 0;
        p->length = 64;
        for (t = 0; t < FZB_TRACKS; t++)
            for (k = 0; k < FZB_STEPS; k++)
                p->step[t][k] = fzb_step_set_on(fzb_step_set_prob(FZB_STEP_DEFAULT, 50), 1);
        for (k = 0; p->nlocks < FZB_PATTERN_LOCKS; k++)
            (void)fzb_pattern_set_lock(p, k % 8u, (k / 8u) % 64u, (k / 512u) % FZB_P_COUNT, 9);
    }
    n = fzb_save_object_pattern(&A.pattern[0], obj, sizeof obj);
    CHECK(n > 0 && (uint32_t)n <= FZB_OBJECT_MAX, "the largest pattern object fits a store object: %d of %u bytes", n,
          FZB_OBJECT_MAX);
    n = fzb_save_object_project(&A, obj, sizeof obj);
    CHECK(n > 0 && (uint32_t)n <= FZB_OBJECT_MAX, "the project object fits: %d bytes", n);
    n = fzb_save_fzb(&A, file, sizeof file);
    CHECK(n > 0 && (uint32_t)n <= FZB_FILE_MAX, "the largest .fzb: %d of %u bytes", n, FZB_FILE_MAX);
    CHECK(fzb_save_fzb(&A, file, 1000) == FZB_FMT_E_SPACE, "too small a buffer: refused, not overrun");
    fzb_project_init(&A);
    n = fzb_save_fzb(&A, file, sizeof file);
    printf("an empty project's .fzb: %d bytes\n", n);
    CHECK(n > 0 && n < 2000, "an empty project is small: %d bytes", n);
}

typedef struct {
    uint8_t *b;
    uint32_t n, cap;
} mem_sink_t;
static int sink(void *ctx, const uint8_t *b, uint32_t n)
{
    mem_sink_t *m = (mem_sink_t *)ctx;
    if (n > m->cap - m->n)
        return -1;
    memcpy(m->b + m->n, b, n);
    m->n += n;
    return 0;
}

static void test_streaming(void)
{
    static uint8_t staging[FZB_SECTION_MAX];
    mem_sink_t m = {file2, 0, sizeof file2};
    int32_t n, s;
    uint32_t pos = 0;
    reference(&A);
    n = fzb_save_fzb(&A, file, sizeof file);
    s = fzb_save_sections(&A, sink, &m, staging, sizeof staging);
    CHECK(n > 0 && s == n - (int32_t)FZB_FILE_HEADER && !memcmp(file + FZB_FILE_HEADER, file2, (size_t)s),
          "streamed sections equal the file's body: %d, %d", s, n);
    fzb_project_init(&B);                       /* and back, a section at a time */
    while (pos + 4u <= m.n) {
        uint32_t len = (uint32_t)file2[pos + 2u] | (uint32_t)file2[pos + 3u] << 8;
        fzb_load_section(&B, file2[pos], file2[pos + 1u], file2 + pos + 4u, len);
        pos += 4u + len;
    }
    CHECK(fzb_load_finish(&B, FZB_FORMAT_VERSION) == FZB_FMT_OK && pc_same(&A, &B), "loaded a section at a time");
}

static void test_reference(int write)
{
    FILE *f;
    int32_t n;
    long got;
    reference(&A);
    fzb_project_sanitise(&A);
    n = fzb_save_fzb(&A, file, sizeof file);
    if (write) {
        f = fopen(REF, "wb");
        if (!f || fwrite(file, 1, (size_t)n, f) != (size_t)n) {
            printf("cannot write %s\n", REF);
            exit(2);
        }
        fclose(f);
        printf("wrote %s, %d bytes\n", REF, n);
        return;
    }
    f = fopen(REF, "rb");
    CHECK(f != NULL, "the reference file %s is there", REF);
    if (!f)
        return;
    got = (long)fread(file2, 1, sizeof file2, f);
    fclose(f);
    CHECK(got == (long)n && !memcmp(file, file2, (size_t)n),
          "this build writes the reference project byte for byte as version 1 did (%ld, %d bytes)", got, n);
    CHECK(fzb_load_fzb(&B, file2, (uint32_t)got) == FZB_FMT_OK && pc_same(&A, &B), "and reads the reference file");
}

static void test_damage(void)
{
    int32_t n;
    fzb_project_init(&F);
    reference(&A);
    n = fzb_save_fzb(&A, file, sizeof file);
    memcpy(file2, file, (size_t)n);
    file2[100] ^= 0x10u;
    CHECK(fzb_load_fzb(&B, file2, (uint32_t)n) == FZB_FMT_E_CRC && pc_same(&B, &F), "a changed byte: damaged, nothing loaded");
    CHECK(fzb_load_fzb(&B, file, (uint32_t)n - 1u) == FZB_FMT_E_SHORT, "cut short by a byte");
    CHECK(fzb_load_fzb(&B, file, 10) == FZB_FMT_E_SHORT, "shorter than its header");
    memcpy(file2, file, (size_t)n);
    file2[0] = 'X';
    CHECK(fzb_load_fzb(&B, file2, (uint32_t)n) == FZB_FMT_E_MAGIC, "not a project");
    memcpy(file2, file, (size_t)n);
    file2[4] = 2;
    CHECK(fzb_load_fzb(&B, file2, (uint32_t)n) == FZB_FMT_E_NEWER && pc_same(&B, &F), "version 2: from a newer FizzBang");
    file2[4] = 0;
    CHECK(fzb_load_fzb(&B, file2, (uint32_t)n) == FZB_FMT_E_MAGIC, "version 0: not a project");
    {
        uint8_t obj[8] = {'F', 'Z', FZB_OBJ_PATTERN, 9, 0, 0, 0, 0};
        CHECK(fzb_load_object_pattern(&B.pattern[0], obj, 8) == FZB_FMT_E_NEWER, "a newer pattern object: refused");
        obj[2] = FZB_OBJ_PROJECT;
        obj[3] = 1;
        CHECK(fzb_load_object_pattern(&B.pattern[0], obj, 8) == FZB_FMT_E_MAGIC, "a project object is not a pattern");
    }
}

/* a file from an older or newer version 1 writer: fewer parameters in a sound, a shorter master, an unknown section,
 * a longer project section */
static void test_compat(void)
{
    uint8_t *w = file;
    uint32_t i, crc, body;
#define PUT(v) (*w++ = (uint8_t)(v))
    memset(file, 0, 64);
    w = file + FZB_FILE_HEADER;
    PUT(FZB_SEC_PROJECT), PUT(0), PUT(16 + 2 + 1 + 1 + 1 + 4 + 3), PUT(0);
    memcpy(w, "OLD SONG\0\0\0\0\0\0\0\0", 16), w += 16;
    PUT(1250 & 0xFF), PUT(1250 >> 8), PUT(60), PUT(10), PUT(0), PUT(7), PUT(0), PUT(0), PUT(0);
    PUT(0xAA), PUT(0xBB), PUT(0xCC);            /* a later field this version does not know */
    PUT(FZB_SEC_MASTER), PUT(0), PUT(1 + 3), PUT(0), PUT(3), PUT(1), PUT(2), PUT(3);
    PUT(0x77), PUT(0), PUT(5), PUT(0), PUT(1), PUT(2), PUT(3), PUT(4), PUT(5);   /* an unknown section */
    PUT(FZB_SEC_SOUND), PUT(2), PUT(12 + 1 + 40 + 1), PUT(0);
    memcpy(w, "SHORT\0\0\0\0\0\0\0", 12), w += 12;
    PUT(40);
    for (i = 0; i < 40u; i++)
        PUT(fzb_sound_info[i].lo);
    PUT(0);                                     /* no macros */
    body = (uint32_t)(w - file) - FZB_FILE_HEADER;
    crc = fzb_crc32(0, file + FZB_FILE_HEADER, body);
    memcpy(file, "FZBP", 4);
    file[4] = 1, file[6] = FZB_FILE_HEADER;
    for (i = 0; i < 4u; i++) {
        file[8u + i] = (uint8_t)(body >> (8u * i));
        file[12u + i] = (uint8_t)(crc >> (8u * i));
    }
    CHECK(fzb_load_fzb(&B, file, FZB_FILE_HEADER + body) == FZB_FMT_OK, "a file with fewer and unknown fields loads");
    CHECK(!strcmp(B.name, "OLD SONG") && B.tempo10 == 1250u && B.swing == 60u && B.seed == 7u, "its project fields");
    CHECK(B.master.p[0] == 1u && B.master.p[2] == 3u && B.master.p[5] == fzb_master_info[5].def,
          "a short master: the rest at their defaults");
    CHECK(!strcmp(B.sound_name[2], "SHORT") && B.kit[2].p[39] == fzb_sound_info[39].lo &&
              B.kit[2].p[40] == fzb_sound_info[40].def && B.kit[2].p[FZB_P_COUNT - 1] == fzb_sound_info[FZB_P_COUNT - 1].def,
          "a sound with 40 parameters: the rest at their defaults");
    CHECK(pc_valid(&B), "and the result is valid");
}

int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "--write-reference")) {
        test_reference(1);
        return 0;
    }
    test_round_trip();
    test_objects();
    test_sizes();
    test_streaming();
    test_reference(0);
    test_damage();
    test_compat();
    printf("format tests: %d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
