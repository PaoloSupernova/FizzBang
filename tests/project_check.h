/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* Test helpers for projects: a random valid project from a seed, a field-by-field comparison, and a validity check
 * (each field in range, the locks sorted, unique and capped), which a loaded project must always pass. */
#ifndef FZB_PROJECT_CHECK_H
#define FZB_PROJECT_CHECK_H
#include <string.h>
#include "fzb_project.h"

static uint32_t pc_rng = 1;
static uint32_t pc_r(uint32_t n)
{
    pc_rng ^= pc_rng << 13;
    pc_rng ^= pc_rng >> 17;
    pc_rng ^= pc_rng << 5;
    return n ? pc_rng % n : 0u;
}

/* density: 0..100, how many steps and locks to fill */
static void pc_random_project(fzb_project_t *p, uint32_t seed, uint32_t density)
{
    static const char CH[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -";
    uint32_t i, t, s, k;
    pc_rng = seed ? seed : 1u;
    fzb_project_init(p);
    for (i = 0; i < 1u + pc_r(FZB_NAME_LEN - 1u); i++)
        p->name[i] = CH[pc_r(26)];
    p->tempo10 = (uint16_t)(300u + pc_r(2701));
    p->swing = (uint8_t)(50u + pc_r(26));
    p->accent = (uint8_t)pc_r(128);
    p->mutes = (uint8_t)pc_r(256);
    p->seed = pc_rng;
    p->song_len = (uint8_t)pc_r(FZB_SONG_ROWS + 1u);
    p->song_loop = (uint8_t)pc_r(2);
    for (i = 0; i < p->song_len; i++) {
        p->song[i].pattern = (uint8_t)pc_r(FZB_PATTERNS);
        p->song[i].repeats = (uint8_t)(1u + pc_r(16));
    }
    for (i = 0; i < FZB_M_COUNT; i++)
        p->master.p[i] = (uint8_t)(fzb_master_info[i].lo + pc_r(fzb_master_info[i].hi - fzb_master_info[i].lo + 1u));
    for (t = 0; t < FZB_TRACKS; t++) {
        for (i = 0; i < FZB_P_COUNT; i++)
            p->kit[t].p[i] = (uint8_t)(fzb_sound_info[i].lo + pc_r(fzb_sound_info[i].hi - fzb_sound_info[i].lo + 1u));
        for (i = 0; i < FZB_MACROS; i++)
            for (k = 0; k < FZB_MACRO_TARGETS; k++)
                if (pc_r(2)) {
                    p->kit[t].macro[i][k].param = (uint8_t)pc_r(FZB_P_MACRO1);
                    p->kit[t].macro[i][k].depth = (int8_t)((int)pc_r(128) - 64);
                }
        for (i = 0; i < 1u + pc_r(FZB_SOUND_NAME_LEN - 1u); i++)
            p->sound_name[t][i] = CH[pc_r(sizeof CH - 1u)];
        p->sound_name[t][0] = 'A';
    }
    for (i = 0; i < FZB_PATTERNS; i++) {
        fzb_pattern_t *pt = &p->pattern[i];
        if (pc_r(100) >= density)
            continue;
        pt->length = (uint8_t)(1u + pc_r(FZB_STEPS));
        for (t = 0; t < FZB_TRACKS; t++) {
            pt->track_len[t] = (uint8_t)(pc_r(3) ? 0u : pc_r(FZB_STEPS + 1u));
            pt->track_swing[t] = (uint8_t)(pc_r(3) ? 0u : 50u + pc_r(26));
            for (s = 0; s < FZB_STEPS; s++)
                if (pc_r(100) < density)
                    pt->step[t][s] = fzb_step_clean(pc_rng);
        }
        for (k = 0; k < density * 3u; k++)
            (void)fzb_pattern_set_lock(pt, pc_r(FZB_TRACKS), pc_r(FZB_STEPS), pc_r(FZB_P_COUNT), pc_r(128));
    }
}

static int pc_same(const fzb_project_t *a, const fzb_project_t *b)
{
    uint32_t i, t;
    if (strcmp(a->name, b->name) || a->tempo10 != b->tempo10 || a->swing != b->swing || a->accent != b->accent ||
        a->mutes != b->mutes || a->song_len != b->song_len || a->song_loop != b->song_loop || a->seed != b->seed)
        return 0;
    if (memcmp(a->master.p, b->master.p, FZB_M_COUNT))
        return 0;
    for (i = 0; i < a->song_len; i++)
        if (a->song[i].pattern != b->song[i].pattern || a->song[i].repeats != b->song[i].repeats)
            return 0;
    for (t = 0; t < FZB_TRACKS; t++) {
        if (memcmp(a->kit[t].p, b->kit[t].p, FZB_P_COUNT) || strcmp(a->sound_name[t], b->sound_name[t]))
            return 0;
        for (i = 0; i < FZB_MACROS * FZB_MACRO_TARGETS; i++) {
            const fzb_macro_target_t *x = &a->kit[t].macro[i / 4u][i % 4u], *y = &b->kit[t].macro[i / 4u][i % 4u];
            if (x->param != y->param || x->depth != y->depth)
                return 0;
        }
    }
    for (i = 0; i < FZB_PATTERNS; i++) {
        const fzb_pattern_t *x = &a->pattern[i], *y = &b->pattern[i];
        if (x->length != y->length || memcmp(x->track_len, y->track_len, 8) || memcmp(x->track_swing, y->track_swing, 8) ||
            memcmp(x->step, y->step, sizeof x->step) || x->nlocks != y->nlocks ||
            memcmp(x->lock, y->lock, x->nlocks * sizeof x->lock[0]))
            return 0;
    }
    return 1;
}

static int pc_pattern_valid(const fzb_pattern_t *p)
{
    uint32_t t, s, i, run = 0;
    if (p->length < 1u || p->length > FZB_STEPS || p->nlocks > FZB_PATTERN_LOCKS)
        return 0;
    for (t = 0; t < FZB_TRACKS; t++) {
        if (p->track_len[t] > FZB_STEPS || (p->track_swing[t] && (p->track_swing[t] < 50u || p->track_swing[t] > 75u)))
            return 0;
        for (s = 0; s < FZB_STEPS; s++)
            if (fzb_step_clean(p->step[t][s]) != p->step[t][s])
                return 0;
    }
    for (i = 0; i < p->nlocks; i++) {
        const fzb_plock_t *l = &p->lock[i];
        if (l->track >= FZB_TRACKS || l->step >= FZB_STEPS || l->param >= FZB_P_COUNT ||
            l->value < fzb_sound_info[l->param].lo || l->value > fzb_sound_info[l->param].hi)
            return 0;
        if (i) {
            const fzb_plock_t *m = &p->lock[i - 1u];
            uint32_t ka = (uint32_t)m->track << 14 | (uint32_t)m->step << 7 | m->param;
            uint32_t kb = (uint32_t)l->track << 14 | (uint32_t)l->step << 7 | l->param;
            if (ka >= kb)
                return 0;
            run = (m->track == l->track && m->step == l->step) ? run + 1u : 1u;
        } else {
            run = 1;
        }
        if (run > FZB_STEP_LOCKS)
            return 0;
    }
    return 1;
}

static int pc_valid(const fzb_project_t *p)
{
    uint32_t i, t, k, end = 0;
    for (i = 0; i < FZB_NAME_LEN && p->name[i]; i++)
        if (!fzb_name_char_ok(p->name[i]))
            return 0;
    if (i == 0u || i >= FZB_NAME_LEN)
        return 0;
    for (; i < FZB_NAME_LEN; i++)
        end |= (uint8_t)p->name[i];
    if (end || p->tempo10 < 300u || p->tempo10 > 3000u || p->swing < 50u || p->swing > 75u || p->accent > 127u ||
        p->song_len > FZB_SONG_ROWS || p->song_loop > 1u)
        return 0;
    for (i = 0; i < FZB_SONG_ROWS; i++)
        if (p->song[i].pattern >= FZB_PATTERNS || p->song[i].repeats < 1u || p->song[i].repeats > 16u)
            return 0;
    for (i = 0; i < FZB_M_COUNT; i++)
        if (p->master.p[i] < fzb_master_info[i].lo || p->master.p[i] > fzb_master_info[i].hi)
            return 0;
    for (t = 0; t < FZB_TRACKS; t++) {
        for (i = 0; i < FZB_P_COUNT; i++)
            if (p->kit[t].p[i] < fzb_sound_info[i].lo || p->kit[t].p[i] > fzb_sound_info[i].hi)
                return 0;
        for (i = 0; i < FZB_MACROS; i++)
            for (k = 0; k < FZB_MACRO_TARGETS; k++) {
                const fzb_macro_target_t *m = &p->kit[t].macro[i][k];
                if (!(m->param < FZB_P_MACRO1 || m->param == FZB_P_COUNT) || m->depth < -64 || m->depth > 63)
                    return 0;
            }
        for (i = 0; i < FZB_SOUND_NAME_LEN && p->sound_name[t][i]; i++)
            if (!fzb_name_char_ok(p->sound_name[t][i]))
                return 0;
        if (i == 0u || i >= FZB_SOUND_NAME_LEN)
            return 0;
    }
    for (i = 0; i < FZB_PATTERNS; i++)
        if (!pc_pattern_valid(&p->pattern[i]))
            return 0;
    return 1;
}

#endif
