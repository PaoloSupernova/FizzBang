/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* The loader fuzzer. Two ways to run it:
 *   fuzz_format [ITERATIONS] [SEED]   a mutation fuzzer, no extra tools: valid files and objects, mutated (bits,
 *                                     bytes, insertions, deletions, cuts, chunk copies, length fields), half of them
 *                                     with their CRC and length fixed so the section parser sees them
 *   built with -DFZB_LIBFUZZER and clang -fsanitize=fuzzer: LLVMFuzzerTestOneInput, the same checks
 * Each input goes through the three loaders. None may crash or read out of bounds (run it under the sanitisers), and
 * whatever they leave behind must be a valid project or pattern. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fzb_format.h"
#include "project_check.h"

static fzb_project_t P;

static int check(const uint8_t *d, uint32_t n)
{
    int bad = 0;
    (void)fzb_load_fzb(&P, d, n);
    bad |= !pc_valid(&P);
    (void)fzb_load_object_project(&P, d, n);
    bad |= !pc_valid(&P);
    (void)fzb_load_object_pattern(&P.pattern[3], d, n);
    bad |= !pc_pattern_valid(&P.pattern[3]);
    (void)fzb_object_stamp(d, n);               /* (the save stamp's reader walks the sections too) */
    return bad;
}

#ifdef FZB_LIBFUZZER
int LLVMFuzzerTestOneInput(const uint8_t *d, size_t n);
int LLVMFuzzerTestOneInput(const uint8_t *d, size_t n)
{
    if (check(d, (uint32_t)n))
        abort();
    return 0;
}
#else

static uint32_t rs = 1;
static uint32_t r(uint32_t n)
{
    rs ^= rs << 13;
    rs ^= rs >> 17;
    rs ^= rs << 5;
    return n ? rs % n : 0u;
}

#define SEEDS 6u
static uint8_t seed_b[SEEDS][FZB_FILE_MAX];
static uint32_t seed_n[SEEDS];
static uint8_t buf[FZB_FILE_MAX + 4096u];

static void fix(uint8_t *b, uint32_t n)        /* a mutant .fzb with its header made right again */
{
    uint32_t body, crc, i;
    if (n < FZB_FILE_HEADER || memcmp(b, "FZBP", 4))
        return;
    b[6] = FZB_FILE_HEADER;
    b[7] = 0;
    body = n - FZB_FILE_HEADER;
    crc = fzb_crc32(0, b + FZB_FILE_HEADER, body);
    for (i = 0; i < 4u; i++) {
        b[8u + i] = (uint8_t)(body >> (8u * i));
        b[12u + i] = (uint8_t)(crc >> (8u * i));
    }
}

int main(int argc, char **argv)
{
    uint32_t iters = argc > 1 ? (uint32_t)strtoul(argv[1], 0, 10) : 20000u, i, bad = 0;
    rs = argc > 2 ? (uint32_t)strtoul(argv[2], 0, 10) : 12345u;
    if (!rs)
        rs = 1;
    for (i = 0; i < SEEDS; i++) {             /* seeds: sparse projects (small files), two objects */
        pc_random_project(&P, 77u + i, i < 4u ? 3u + i * 4u : 20u);
        if (i < 4u)
            seed_n[i] = (uint32_t)fzb_save_fzb(&P, seed_b[i], FZB_FILE_MAX);
        else if (i == 4u)
            seed_n[i] = (uint32_t)fzb_save_object_project(&P, seed_b[i], FZB_FILE_MAX);
        else
            seed_n[i] = (uint32_t)fzb_save_object_pattern(&P.pattern[0], seed_b[i], FZB_FILE_MAX);
    }
    for (i = 0; i < iters; i++) {
        uint32_t s = r(SEEDS), n = seed_n[s], m, k;
        memcpy(buf, seed_b[s], n);
        for (m = 1u + r(8); m; m--) {
            uint32_t at = n ? r(n) : 0u;
            switch (r(8)) {
            case 0:
                if (n)
                    buf[at] ^= (uint8_t)(1u << r(8));
                break;
            case 1:
                if (n)
                    buf[at] = (uint8_t)r(256);
                break;
            case 2:                             /* insert */
                if (n < sizeof buf - 1u) {
                    memmove(buf + at + 1u, buf + at, n - at);
                    buf[at] = (uint8_t)r(256);
                    n++;
                }
                break;
            case 3:                             /* delete */
                if (n) {
                    memmove(buf + at, buf + at + 1u, n - at - 1u);
                    n--;
                }
                break;
            case 4:                             /* cut */
                n = at;
                break;
            case 5:                             /* copy a chunk over another place */
                if (n > 8u) {
                    uint32_t len = 1u + r(64), from = r(n);
                    if (len > n - at)
                        len = n - at;
                    if (len > n - from)
                        len = n - from;
                    memmove(buf + at, buf + from, len);
                }
                break;
            case 6:                             /* a 16-bit field (a section length, a lock count) */
                if (n > 1u && at < n - 1u) {
                    uint32_t v = r(3) ? r(65536) : 0xFFFFu;
                    buf[at] = (uint8_t)v;
                    buf[at + 1u] = (uint8_t)(v >> 8);
                }
                break;
            default:                            /* a step count or parameter count */
                if (n)
                    buf[at] = (uint8_t)(r(2) ? 64u + r(192) : r(8));
                break;
            }
        }
        if (r(2))
            fix(buf, n);
        k = (uint32_t)check(buf, n);
        if (k && bad < 5u) {
            char path[64];
            FILE *f;
            snprintf(path, sizeof path, "build/fuzz_fail_%u.bin", i);
            f = fopen(path, "wb");
            if (f) {
                fwrite(buf, 1, n, f);
                fclose(f);
            }
            printf("FAIL: input %u left an invalid project (%s)\n", i, path);
        }
        bad += k;
    }
    printf("fuzz: %u inputs, %u failed\n", iters, bad);
    return bad ? 1 : 0;
}
#endif
