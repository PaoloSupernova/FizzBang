/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* FizzBang's store layout (app/app.h) on fm1-base's store (base/device/storage.c, as it is, MPL-2.0), against a model
 * NOR flash that can lose power at any erase or program:
 *   - every write lands in the store's places: the pool (0x97000, 69 sectors) and the two pairs (0xDC000, 0xFC000);
 *     never the boot area, the update's staging or the autosave scratch
 *   - the largest objects FizzBang makes fit: a project object and a full pattern object (256 step locks), stamped
 *   - three slots saved whole, again and again: each save of a slot's 17 objects finds room and keeps every previous
 *     copy, and every object loads as last saved
 *   - a power cut at each step of a save leaves the object as it was or as saved, never neither */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t nor[0x100000];
static int cut_after = -1;             /* every erase and program after this many fails (the power is off) */
static uint32_t ops, stray;

static int powered(void)
{
    ops++;
    if (cut_after == 0)
        return 0;
    if (cut_after > 0)
        cut_after--;
    return 1;
}

static int store_place(uint32_t off)  /* the pool, the panel pair, the settings pair */
{
    return (off >= 0x97000u && off < 0xDC000u) || (off >= 0xDC000u && off < 0xDE000u) ||
           (off >= 0xFC000u && off < 0xFE000u);
}

static int st_read(uint32_t off, void *dst, uint32_t n)
{
    memcpy(dst, nor + off, n);
    return 0;
}
static int st_erase(uint32_t off)
{
    if (!store_place(off) || (off & 0xFFFu))
        stray++;
    if (!powered())
        return -9;
    memset(nor + off, 0xFF, 4096);
    return 0;
}
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    const uint8_t *s = src;
    uint32_t i;
    if (!store_place(off) || !store_place(off + n - 1u) || (off & 0xFFu) + n > 256u)
        stray++;
    if (!powered())
        return -9;
    for (i = 0; i < n; i++)
        nor[off + i] &= s[i];
    return 0;
}

#include "app.h"
#include "../base/device/storage.c"
#include "fzb_format.h"
#include "project_check.h"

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

#define NOBJ_POOLED (FZB_SLOTS * FZB_SLOT_OBJS)
static uint8_t want[OBJ_NOBJ][PLAT_STORE_MAX];
static uint32_t want_n[OBJ_NOBJ];
static uint8_t got[PLAT_STORE_MAX];
static fzb_project_t P;

static uint32_t rs = 20261218u;
static uint32_t rnd(uint32_t n)
{
    rs ^= rs << 13;
    rs ^= rs >> 17;
    rs ^= rs << 5;
    return n ? rs % n : 0u;
}

static void make(uint32_t obj, uint32_t stamp)   /* a real object: a random project's part, stamped */
{
    uint32_t i = (obj - OBJ_PROJ0) % FZB_SLOT_OBJS;
    int32_t n;
    if (obj < OBJ_PROJ0) {                         /* the panel and the settings: a few bytes */
        want_n[obj] = 8u + rnd(24);
        for (n = 0; n < (int32_t)want_n[obj]; n++)
            want[obj][n] = (uint8_t)rnd(256);
        return;
    }
    pc_random_project(&P, stamp * 31u + obj, rnd(101));
    n = i ? fzb_save_object_pattern(&P.pattern[i - 1u], want[obj], PLAT_STORE_MAX)
          : fzb_save_object_project(&P, want[obj], PLAT_STORE_MAX);
    n = fzb_object_add_stamp(want[obj], n, PLAT_STORE_MAX, stamp);
    want_n[obj] = n > 0 ? (uint32_t)n : 0u;
}

static int loads(uint32_t obj)
{
    int n = st_load(obj, got, sizeof got);
    return n == (int)want_n[obj] && !memcmp(got, want[obj], want_n[obj]);
}

static uint32_t all_load(void)
{
    uint32_t o, ok = 0;
    for (o = 0; o < OBJ_NOBJ; o++)
        ok += (uint32_t)(!want_n[o] || loads(o));
    return ok;
}

static void test_largest(void)
{
    static uint8_t b[PLAT_STORE_MAX + 64u];
    int32_t n;
    uint32_t t, s, k = 0;
    fzb_project_init(&P);
    for (t = 0; t < FZB_TRACKS; t++)              /* every step on and away from its default, 256 locks */
        for (s = 0; s < FZB_STEPS; s++)
            P.pattern[0].step[t][s] = fzb_step_set_prob(fzb_step_set_on(FZB_STEP_DEFAULT, 1), 1u + (s * 7u + t) % 99u);
    P.pattern[0].length = FZB_STEPS;
    for (k = 0; P.pattern[0].nlocks < FZB_PATTERN_LOCKS && k < 4096u; k++)
        (void)fzb_pattern_set_lock(&P.pattern[0], k % 8u, (k / 8u) % 64u, k < 512u ? FZB_P_TUNE : FZB_P_CUTOFF, k % 100u);
    n = fzb_save_object_pattern(&P.pattern[0], b, sizeof b);
    n = fzb_object_add_stamp(b, n, sizeof b, 0xFFFFFFFFu);
    printf("the largest pattern object: %d bytes of %u (256 locks)\n", (int)n, PLAT_STORE_MAX);
    CHECK(n > 0 && (uint32_t)n <= PLAT_STORE_MAX && P.pattern[0].nlocks == FZB_PATTERN_LOCKS,
          "a full pattern object with its stamp fits the store: %d", (int)n);
    pc_random_project(&P, 99u, 100);
    for (t = 0; t < FZB_TRACKS; t++)
        memset(P.sound_name[t], 'W', FZB_SOUND_NAME_LEN - 1u);
    memset(P.name, 'W', FZB_NAME_LEN - 1u);
    n = fzb_save_object_project(&P, b, sizeof b);
    n = fzb_object_add_stamp(b, n, sizeof b, 0xFFFFFFFFu);
    printf("a project object: %d bytes\n", (int)n);
    CHECK(n > 0 && (uint32_t)n <= PLAT_STORE_MAX, "a project object with its stamp fits the store: %d", (int)n);
}

static void test_slots(void)
{
    uint32_t round, o, room_ok = 1, load_ok = 1, save_ok = 1;
    memset(nor, 0xFF, sizeof nor);
    CHECK(st_pool_boot() == 0, "the pool's first start on empty flash");
    for (o = 0; o < OBJ_NOBJ; o++) {              /* every object once */
        make(o, 1);
        if (o != OBJ_PANEL)
            save_ok &= st_save(o, want[o], want_n[o]) == 0;
        else
            want_n[o] = 0;
    }
    CHECK(save_ok && all_load() == OBJ_NOBJ, "all 53 objects saved and loaded");
    printf("the pool's room with three full slots: %d sectors\n", st_pool_room());
    CHECK(st_pool_room() >= (int)FZB_SLOT_OBJS, "room for a whole slot's save beside three full slots: %d",
          st_pool_room());
    for (round = 0; round < 200u; round++) {      /* slots saved whole, the project object last, as data.c does */
        uint32_t s = rnd(FZB_SLOTS), i;
        room_ok &= st_pool_room() >= (int)FZB_SLOT_OBJS;
        for (i = 1; i <= FZB_SLOT_OBJS; i++) {
            uint32_t obj = OBJ_PROJ0 + s * FZB_SLOT_OBJS + i % FZB_SLOT_OBJS;
            if (i % FZB_SLOT_OBJS && rnd(3) == 0u)
                continue;                         /* (an unchanged pattern is not written) */
            make(obj, round + 2u);
            save_ok &= st_save(obj, want[obj], want_n[obj]) == 0;
        }
        if (round % 7u == 0u) {
            make(OBJ_SETTINGS, round);
            save_ok &= st_save(OBJ_SETTINGS, want[OBJ_SETTINGS], want_n[OBJ_SETTINGS]) == 0;
        }
        load_ok &= all_load() == OBJ_NOBJ;
    }
    CHECK(save_ok, "200 slot saves: every object saved");
    CHECK(load_ok, "after each: every object loads as last saved");
    CHECK(room_ok, "before each: room for the slot's 17 objects, so each keeps its previous copy");
    CHECK(stray == 0u, "every erase and program inside the store's places: %u outside", stray);
}

static void test_cuts(void)
{
    static const uint32_t OBJ[3] = {OBJ_PROJ0, OBJ_PROJ0 + 5u, OBJ_PROJ0 + 2u * FZB_SLOT_OBJS + 16u};
    static uint8_t before[PLAT_STORE_MAX];
    uint32_t j, k, total = 0, old = 0, neu = 0, neither = 0;
    for (j = 0; j < 3u; j++) {
        uint32_t obj = OBJ[j], ops_one, before_n = want_n[obj];
        memcpy(before, want[obj], before_n);
        make(obj, 9000u + j);
        ops = 0;
        (void)st_save(obj, want[obj], want_n[obj]);
        ops_one = ops;
        (void)st_save(obj, before, before_n);     /* (back as it was) */
        for (k = 0; k <= ops_one; k++) {          /* cut after k operations; k = all of them: no cut */
            int n;
            cut_after = (int)k;
            (void)st_save(obj, want[obj], want_n[obj]);
            cut_after = -1;
            st_pool_scan = APP_STORE_POOL_OLD;    /* (a start after the cut: storage.c's RAM as at boot) */
            (void)st_pool_boot();
            n = st_load(obj, got, sizeof got);
            if (n == (int)want_n[obj] && !memcmp(got, want[obj], want_n[obj]))
                neu++;
            else if (n == (int)before_n && !memcmp(got, before, before_n))
                old++;
            else
                neither++;
            if (st_save(obj, before, before_n))   /* (back as it was for the next cut) */
                neither++;
            total++;
        }
        memcpy(want[obj], before, before_n);
        want_n[obj] = before_n;
    }
    printf("saves cut at each of their flash operations (%u cuts): %u left the old copy, %u the new, %u neither\n",
           total, old, neu, neither);
    CHECK(neither == 0u && old + neu == total && neu >= 3u, "a power cut anywhere in a save: the old copy or the new");
    CHECK(all_load() == OBJ_NOBJ, "after the cuts, every object loads");
    CHECK(stray == 0u, "still nothing outside the store's places: %u", stray);
}

int main(void)
{
    test_largest();
    test_slots();
    test_cuts();
    printf("store tests: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
