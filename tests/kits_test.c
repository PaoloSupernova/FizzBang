/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* The factory kits (kits/, app/engine/kits.c, docs/KITS.md): what the generator made loads as a valid project, keeps
 * the shared track layout, round-trips through the .fzb format, fits the autosave scratch (so a demo can be
 * autosaved and sent as a file), and each demo song plays patterns that have steps. */
#include <stdio.h>
#include <string.h>
#include "fzb_kits.h"
#include "fzb_format.h"
#include "project_check.h"

static int fails, checks;
#define CHECK(c, ...)                        \
    do {                                     \
        checks++;                            \
        if (!(c)) {                          \
            fails++;                         \
            printf("FAIL %s:%d: ", __FILE__, __LINE__); \
            printf(__VA_ARGS__);             \
            printf("\n");                    \
        }                                    \
    } while (0)

static fzb_project_t A, B;
static uint8_t buf[FZB_FILE_MAX];

static int name_ok(const char *n, uint32_t most)
{
    uint32_t i, digits = 0;
    if (!n[0] || strlen(n) > most || n[0] == ' ')
        return 0;
    for (i = 0; n[i]; i++) {
        if (!fzb_name_char_ok(n[i]))
            return 0;
        digits = n[i] >= '0' && n[i] <= '9' ? digits + 1u : 0u;
        if (digits >= 3u)                    /* (no model numbers: brief section 2.1) */
            return 0;
    }
    return 1;
}

static uint32_t steps_on(const fzb_pattern_t *p)
{
    uint32_t t, s, n = 0;
    for (t = 0; t < FZB_TRACKS; t++)
        for (s = 0; s < FZB_STEPS; s++)
            n += (uint32_t)fzb_step_on(p->step[t][s]);
    return n;
}

int main(void)
{
    uint32_t k, t, p, i, j;
    CHECK(fzb_kit_count() == 9u, "nine kits: the Init kit and eight factory kits (%u)", fzb_kit_count());
    CHECK(fzb_kit(fzb_kit_count()) == 0, "no kit past the last");
    CHECK(!strcmp(fzb_kit(FZB_KIT_INIT)->name, "INIT") && fzb_kit(FZB_KIT_INIT)->npatterns == 0u,
          "kit 0 is the Init kit, with no patterns");
    for (k = 0; k < fzb_kit_count(); k++) {
        const fzb_kit_t *kit = fzb_kit(k);
        int32_t n;
        fzb_kit_demo(k, &A);
        B = A;
        fzb_project_sanitise(&B);
        CHECK(!memcmp(&A, &B, sizeof A), "%s: every value already in range", kit->name);
        CHECK(name_ok(kit->name, FZB_NAME_LEN - 1u) && !strcmp(A.name, kit->name), "%s: the name", kit->name);
        for (t = 0; t < FZB_TRACKS; t++) {
            CHECK(name_ok(A.sound_name[t], FZB_SOUND_NAME_LEN - 1u), "%s: sound %u's name '%s'", kit->name, t + 1u,
                  A.sound_name[t]);
            for (i = 0; i < FZB_MACROS; i++)
                for (j = 0; j < FZB_MACRO_TARGETS; j++)
                    CHECK(A.kit[t].macro[i][j].param < FZB_P_MACRO1 || A.kit[t].macro[i][j].param == FZB_P_COUNT,
                          "%s: sound %u, macro %u moves a sound parameter or nothing", kit->name, t + 1u, i + 1u);
            for (i = 0; i < FZB_MACROS; i++)
                CHECK(A.kit[t].macro[i][0].param < FZB_P_COUNT, "%s: sound %u has macro %u", kit->name, t + 1u, i + 1u);
        }
        CHECK(A.kit[3].p[FZB_P_CHOKE] != 0u && (!A.kit[4].p[FZB_P_CHOKE] || A.kit[3].p[FZB_P_CHOKE] == A.kit[4].p[FZB_P_CHOKE]),
              "%s: track 4 (a closed hat) chokes, and track 5 with it when it is an open hat", kit->name);
        n = fzb_save_fzb(&A, buf, sizeof buf);
        CHECK(n > 0 && fzb_load_fzb(&B, buf, (uint32_t)n) == FZB_FMT_OK && pc_same(&A, &B),
              "%s: the demo round-trips through a .fzb", kit->name);
        CHECK(n > 0 && (uint32_t)n - FZB_FILE_HEADER <= 44924u, "%s: the demo fits the autosave scratch (%d bytes)",
              kit->name, (int)n);
        if (k == FZB_KIT_INIT)
            continue;
        CHECK(kit->npatterns >= 1u && A.song_len >= 1u, "%s: a demo, with a song", kit->name);
        for (p = 0; p < kit->npatterns; p++)
            CHECK(steps_on(&A.pattern[kit->pattern[p].index]) >= 8u, "%s: demo pattern %u has steps", kit->name,
                  kit->pattern[p].index + 1u);
        for (i = 0; i < A.song_len; i++)
            CHECK(steps_on(&A.pattern[A.song[i].pattern]) > 0u, "%s: song row %u plays a pattern with steps",
                  kit->name, i + 1u);
        CHECK(A.tempo10 >= 600u && A.tempo10 <= 2000u, "%s: a tempo a style would use (%u.%u BPM)", kit->name,
              A.tempo10 / 10u, A.tempo10 % 10u);
        /* LOAD KIT: the sounds and the master change, the patterns stay */
        fzb_kit_load(FZB_KIT_INIT, &A);
        fzb_kit_demo(k, &B);
        CHECK(!memcmp(A.pattern, B.pattern, sizeof A.pattern) && memcmp(A.kit, B.kit, sizeof A.kit),
              "%s: LOAD KIT changes the sounds and keeps the patterns", kit->name);
    }
    for (k = 0; k < fzb_kit_count(); k++)                     /* no two kits share a sound */
        for (j = k + 1u; j < fzb_kit_count(); j++) {
            fzb_kit_demo(k, &A);
            fzb_kit_demo(j, &B);
            for (t = 0; t < FZB_TRACKS; t++)
                for (p = 0; p < FZB_TRACKS; p++)
                    CHECK(memcmp(A.kit[t].p, B.kit[p].p, sizeof A.kit[t].p), "kits %u and %u share a sound", k, j);
        }
    printf("kits tests: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
