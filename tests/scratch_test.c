/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* The autosave scratch area's tests, on a model of the FM-1's NOR flash (a program can only clear bits, an erase sets
 * a sector to FF) that can lose power at any step: mid-erase it leaves the sector half erased, mid-program it leaves
 * part of the bytes written, and after that nothing works until the "reboot". After a cut at each step of a save,
 * the area must hold the old data whole, or the new data whole once the save had committed: never a mix. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fzb_scratch.h"

#define FLASH (1024u * 1024u)
#define A_BASE 0xE5000u
#define B_BASE (0xE5000u + 11u * 4096u)
#define SECTORS 11u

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

static uint8_t flash[FLASH];
static uint32_t ops, cut_at;                   /* cut_at 0: no cut */
static int dead;
static uint32_t frs = 99;
static uint32_t fr(uint32_t n)
{
    frs ^= frs << 13;
    frs ^= frs >> 17;
    frs ^= frs << 5;
    return n ? frs % n : 0u;
}

static int op(void)                            /* 1: this operation is the one the power is cut in */
{
    if (dead)
        return -1;
    if (cut_at && ++ops == cut_at) {
        dead = 1;
        return 1;
    }
    return 0;
}

static uint32_t erases;
static int f_erase(void *ctx, uint32_t off)
{
    int c = op();
    uint32_t i;
    (void)ctx;
    erases++;
    if (c < 0 || off % 4096u || off >= FLASH)
        return -1;
    for (i = 0; i < 4096u; i++)
        if (c == 0 || fr(2))                    /* cut mid-erase: some bytes erased, some not */
            flash[off + i] = 0xFF;
    return c ? -1 : 0;
}

static int f_write(void *ctx, uint32_t off, const void *src, uint32_t n)
{
    int c = op();
    uint32_t i, upto = n;
    const uint8_t *s = (const uint8_t *)src;
    (void)ctx;
    if (c < 0 || off / 4096u != (off + n - 1u) / 4096u)
        return -1;
    if (c)
        upto = fr(n + 1u);                      /* cut mid-program: a prefix written */
    for (i = 0; i < upto; i++)
        flash[off + i] &= s[i];                 /* NOR: bits only cleared */
    return c ? -1 : 0;
}

static int f_read(void *ctx, uint32_t off, void *dst, uint32_t n)
{
    (void)ctx;
    if (dead || off + n > FLASH)
        return -1;
    memcpy(dst, flash + off, n);
    return 0;
}

static const fzb_flash_t FL = {f_erase, f_write, f_read, 0};

static uint8_t data_x[44936], data_y[44936], got[44936];

static void fill(uint8_t *d, uint32_t n, uint32_t seed)
{
    uint32_t i, x = seed;
    for (i = 0; i < n; i++) {
        x = x * 1103515245u + 12345u;
        d[i] = (uint8_t)(x >> 16);
    }
}

/* a whole save: begin, erase, append in chunks of 300, commit; or with pieces set, as an import over USB does: each
 * chunk of 512 erasing only the sectors it needs first (fzb_scratch_prepare) */
static int pieces;
static int save(fzb_scratch_t *s, const uint8_t *d, uint32_t n, uint32_t tag)
{
    uint32_t pos = 0, chunk = pieces ? 512u : 300u;
    int e;
    fzb_scratch_begin(s);
    while (!pieces && (e = fzb_scratch_erase_step(s)) > 0)
        ;
    if (!pieces && e < 0)
        return -1;
    while (pos < n) {
        uint32_t m = n - pos < chunk ? n - pos : chunk;
        if ((pieces && fzb_scratch_prepare(s, m)) || fzb_scratch_append(s, d + pos, m))
            return -1;
        pos += m;
    }
    return fzb_scratch_commit(s, tag);
}

static int holds(fzb_scratch_t *s, const uint8_t *d, uint32_t n, uint32_t tag)
{
    uint32_t len, t;
    if (!fzb_scratch_has(s, &len, &t) || len != n || t != tag)
        return 0;
    if (fzb_scratch_read(s, 0, got, n))
        return 0;
    return !memcmp(got, d, n);
}

static void reboot(fzb_scratch_t *s)
{
    dead = 0;
    cut_at = 0;
    ops = 0;
    fzb_scratch_open(s, &FL, A_BASE, B_BASE, SECTORS);
}

static int gaps_clear(void)
{
    uint32_t sec, i;
    for (sec = 0; sec < 2u * SECTORS; sec++)
        for (i = 0; i < 8u; i++)
            if (flash[A_BASE + sec * 4096u + 0xF00u + i] != 0xFFu)
                return 0;
    return 1;
}

int main(void)
{
    static fzb_scratch_t s;
    uint32_t cap, nx = 30000u, ny = 41000u, k, total, old_ok = 0, new_ok = 0, neither = 0;
    memset(flash, 0xFF, sizeof flash);
    fill(data_x, sizeof data_x, 1);
    fill(data_y, sizeof data_y, 2);
    reboot(&s);
    cap = fzb_scratch_capacity(&s);
    CHECK(cap == 44936u, "11 sectors hold %u bytes", cap);
    CHECK(!fzb_scratch_has(&s, 0, 0), "a fresh area holds nothing");
    CHECK(save(&s, data_x, nx, 7) == 0 && holds(&s, data_x, nx, 7), "a save is read back");
    reboot(&s);
    CHECK(holds(&s, data_x, nx, 7), "and found again after a restart");
    CHECK(save(&s, data_y, ny, 8) == 0, "a second save, to the other copy");
    reboot(&s);
    CHECK(holds(&s, data_y, ny, 8), "the newer copy is current");
    CHECK(gaps_clear(), "bytes 0xF00..0xF07 of each sector stay erased");
    CHECK(save(&s, data_x, cap, 9) == 0 && holds(&s, data_x, cap, 9), "a save of the whole capacity");
    reboot(&s);
    CHECK(save(&s, data_y, cap + 1u, 10) == -1, "a byte more is refused");
    CHECK(holds(&s, data_x, cap, 9), "and the current copy stays");
    reboot(&s);
    CHECK(holds(&s, data_x, cap, 9), "after a restart too");

    /* a cut at each operation of a save: count the operations a whole save takes first */
    reboot(&s);
    save(&s, data_y, ny, 11);
    total = 0;
    reboot(&s);
    CHECK(holds(&s, data_y, ny, 11), "the state before the cuts");
    {
        static uint8_t keep[FLASH];
        memcpy(keep, flash, sizeof flash);
        cut_at = 0;
        ops = 0;
        dead = 0;
        {                                       /* count: a counting run with a cut never reached */
            cut_at = 0xFFFFFFFFu;
            save(&s, data_x, nx, 12);
            total = ops;
        }
        for (k = 1; k <= total + 1u; k++) {
            memcpy(flash, keep, sizeof flash);
            reboot(&s);
            cut_at = k;
            ops = 0;
            save(&s, data_x, nx, 12);
            reboot(&s);
            if (holds(&s, data_y, ny, 11))
                old_ok++;
            else if (holds(&s, data_x, nx, 12))
                new_ok++;
            else
                neither++;
        }
    }
    printf("a save takes %u flash operations; a cut at each: %u left the old copy, %u the new, %u neither\n", total,
           old_ok, new_ok, neither);
    CHECK(neither == 0u, "a power cut at any step leaves old or new data whole: %u neither", neither);
    CHECK(new_ok >= 1u && old_ok >= total - 1u, "the new copy only once its head is written");

    /* the same, the data in pieces, each erasing what it needs (an import): over a copy whose later sectors still
     * hold an older save's bytes, then a cut at each operation */
    pieces = 1;
    reboot(&s);
    {
        uint32_t erases_before;
        static uint8_t keep2[FLASH];
        memset(flash, 0xFF, sizeof flash);
        reboot(&s);
        pieces = 0;
        save(&s, data_x, cap, 30);                  /* both copies full of older data */
        save(&s, data_y, cap, 31);
        pieces = 1;
        reboot(&s);
        erases_before = erases;
        CHECK(save(&s, data_x, 5000u, 32) == 0 && holds(&s, data_x, 5000u, 32), "a save in pieces is read back");
        CHECK(erases - erases_before == 2u, "5,000 bytes in pieces erase 2 sectors, not 11: %u", erases - erases_before);
        reboot(&s);
        CHECK(holds(&s, data_x, 5000u, 32), "and is found after a restart, the older bytes past it ignored");
        CHECK(gaps_clear(), "the gaps still erased");
        memcpy(keep2, flash, sizeof flash);
        cut_at = 0xFFFFFFFFu;
        ops = 0;
        save(&s, data_y, ny, 33);
        total = ops;
        old_ok = new_ok = neither = 0;
        for (k = 1; k <= total + 1u; k++) {
            memcpy(flash, keep2, sizeof flash);
            reboot(&s);
            cut_at = k;
            ops = 0;
            save(&s, data_y, ny, 33);
            reboot(&s);
            if (holds(&s, data_x, 5000u, 32))
                old_ok++;
            else if (holds(&s, data_y, ny, 33))
                new_ok++;
            else
                neither++;
        }
        printf("in pieces: %u flash operations; a cut at each: %u left the old copy, %u the new, %u neither\n", total,
               old_ok, new_ok, neither);
        CHECK(neither == 0u && new_ok >= 1u, "in pieces too, a power cut leaves old or new data whole");
        memcpy(flash, keep2, sizeof flash);
        reboot(&s);
    }
    pieces = 0;

    /* a damaged current copy: the other one, older, is used */
    reboot(&s);
    save(&s, data_y, ny, 20);
    save(&s, data_x, nx, 21);
    reboot(&s);
    CHECK(holds(&s, data_x, nx, 21), "the newest");
    flash[(s.cur ? B_BASE : A_BASE) + 5000u] ^= 0x01u;
    reboot(&s);
    CHECK(holds(&s, data_y, ny, 20), "its data damaged: the older copy instead");
    printf("scratch tests: %d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
